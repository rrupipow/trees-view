#include "tree_visualizer.h"
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {
    struct ViewState {
        float zoom = 1.0f;
        ImVec2 pan = ImVec2(0.0f, 0.0f);

        // Границы последней автоматически вписанной раскладки.
        bool hasFittedLayout = false;
        float fittedMinX = 0.0f;
        float fittedMaxX = 0.0f;
        float fittedMinY = 0.0f;
        float fittedMaxY = 0.0f;

        // Состояние анимации удаления. Координаты хранятся в координатах дерева,
        // поэтому анимация сохраняет совместимость с масштабированием и панорамой.
        bool deletionActive = false;
        float deletionTime = 0.0f;
        TreeVisualizer::VisualNode fallingNode;
        ImVec2 fallingStart = ImVec2(0.0f, 0.0f);
        std::unordered_map<int, ImVec2> previousPositions;
    };

    std::unordered_map<std::string, ViewState> viewStates;

    // Единое состояние поиска для всех пяти деревьев.
    // Поэтому значение, введённое в любом поле Find, сразу общее для остальных.
    struct SharedFindState {
        bool active = false;
        int value = 0;
        int inputValue = 0;
    };

    SharedFindState sharedFind;

    constexpr float PADDING_X = 10.0f;
    constexpr float PADDING_Y = 7.0f;

    // Минимальный зазор между границами узлов на одном уровне.
    constexpr float NODE_GAP = 44.0f;
    // Увеличенная высота уровня сохраняет небольшой угол ветвления.
    constexpr float LEVEL_HEIGHT = 190.0f;
    // Минимальное боковое смещение одиночного ребёнка.
    constexpr float CHILD_X_OFFSET = 24.0f;

    constexpr float MIN_ZOOM = 0.05f;
    constexpr float MAX_ZOOM = 2.5f;

    const ImU32 TEXT_COLOR = IM_COL32(245, 245, 245, 255);
    const ImU32 EDGE_COLOR = IM_COL32(130, 145, 165, 255);
    const ImU32 NORMAL_COLOR = IM_COL32(55, 65, 81, 255);
    const ImU32 RED_COLOR = IM_COL32(190, 55, 55, 255);
    const ImU32 BLACK_COLOR = IM_COL32(35, 35, 40, 255);
    const ImU32 BORDER_COLOR = IM_COL32(190, 200, 215, 255);

    // Рассчитывает размер узла с учётом всего текста.
    // Для квадратных и круглых узлов ширина и высота одинаковые.
    void CalculateSize(TreeVisualizer::VisualNode& node) {
        const ImVec2 textSize = ImGui::CalcTextSize(node.label.c_str());

        node.width = textSize.x + PADDING_X * 2.0f;
        node.height = textSize.y + PADDING_Y * 2.0f;

        if (node.square || node.circle) {
            const float side = std::max(node.width, node.height);
            node.width = side;
            node.height = side;
        }
    }

    // Ограничивает отклонение каждого ребра от вертикали 80 градусами.
    // Если горизонтальное смещение слишком велико, увеличивает высоту
    // соответствующего межуровневого промежутка, не меняя координаты X.
    void ApplyTopLevelAngleLimit(
        std::vector<TreeVisualizer::VisualNode>& nodes, const std::vector<std::pair<int, int> >& edges,
        std::size_t firstNode) {
        constexpr float TAN_MAX_ANGLE = 5.67128181962f; // tan(80 degrees)

        if (firstNode >= nodes.size()) return;

        // Определяем глубину каждого узла по исходной равномерной раскладке.
        int maxDepth = 0;
        std::vector<int> depths(nodes.size(), 0);

        for (std::size_t i = firstNode; i < nodes.size(); ++i) {
            const int depth = std::max(0, static_cast<int>(std::round(nodes[i].y / LEVEL_HEIGHT)));
            depths[i] = depth;
            maxDepth = std::max(maxDepth, depth);
        }

        // Для каждого перехода между уровнями находим максимальное
        // горизонтальное смещение среди всех рёбер.
        std::vector<float> maxHorizontal(static_cast<std::size_t>(maxDepth + 1), 0.0f);

        for (const auto& edge: edges) {
            const int parentIndex = edge.first;
            const int childIndex = edge.second;

            if (parentIndex < 0 || childIndex < 0 || static_cast<std::size_t>(parentIndex) < firstNode || static_cast<
                    std::size_t>(childIndex) < firstNode || static_cast<std::size_t>(parentIndex) >= nodes.size() ||
                static_cast<std::size_t>(childIndex) >= nodes.size()) {
                continue;
            }

            const int depth = depths[static_cast<std::size_t>(parentIndex)];
            if (depth < 0 || depth > maxDepth) continue;

            const float horizontal = std::abs(
                nodes[static_cast<std::size_t>(childIndex)].x - nodes[static_cast<std::size_t>(parentIndex)].x);

            maxHorizontal[static_cast<std::size_t>(depth)] = std::max(maxHorizontal[static_cast<std::size_t>(depth)],
                                                                      horizontal);
        }

        // Минимальная высота каждого уровня определяется условием:
        // atan(horizontal / vertical) <= 80 градусов.
        std::vector<float> levelSteps(static_cast<std::size_t>(maxDepth + 1), LEVEL_HEIGHT);

        for (int depth = 0; depth < maxDepth; ++depth) {
            const float requiredHeight = maxHorizontal[static_cast<std::size_t>(depth)] / TAN_MAX_ANGLE;

            levelSteps[static_cast<std::size_t>(depth)] = std::max(LEVEL_HEIGHT, requiredHeight);
        }

        // Пересчитываем Y накопительно: если на одном уровне потребовалось
        // больше места, все следующие уровни сдвигаются ниже.
        std::vector<float> levelY(static_cast<std::size_t>(maxDepth + 1), 0.0f);

        for (int depth = 1; depth <= maxDepth; ++depth) {
            levelY[static_cast<std::size_t>(depth)] =
                    levelY[static_cast<std::size_t>(depth - 1)] + levelSteps[static_cast<std::size_t>(depth - 1)];
        }

        for (std::size_t i = firstNode; i < nodes.size(); ++i) {
            nodes[i].y = levelY[static_cast<std::size_t>(depths[i])];
        }
    }

    // Общий обход для AVL, Red-Black, Splay и Treap.
    // Доступ к конкретным полям Node передаётся через getter-функции.
    // Компактная раскладка бинарного дерева по контурам поддеревьев.
    // Для каждого уровня храним крайние левые и правые границы узлов.
    // При объединении двух поддеревьев сдвигаем их ровно настолько,
    // чтобы контуры не пересекались. Это устраняет экспоненциальное
    // разрастание ширины на симметричных деревьях.
    template <typename Node, typename GetLeft, typename GetRight, typename GetValue, typename GetColor, typename
        GetPriority>
    void BuildBinaryLayout(
        Node* root, std::vector<TreeVisualizer::VisualNode>& nodes, std::vector<std::pair<int, int> >& edges,
        GetLeft getLeft, GetRight getRight, GetValue getValue, GetColor getColor, GetPriority getPriority,
        bool isTreap) {
        if (root == nullptr) return;

        struct LayoutData {
            TreeVisualizer::VisualNode visual;
            Node* left = nullptr;
            Node* right = nullptr;
            float leftOffset = 0.0f;
            float rightOffset = 0.0f;
            std::vector<float> leftContour;
            std::vector<float> rightContour;
        };

        std::unordered_map<Node*, LayoutData> layout;
        std::unordered_set<Node*> measuring;
        std::unordered_set<Node*> measured;

        std::function<void(Node*)> measure = [&](Node* node) {
            if (node == nullptr || measured.count(node) || measuring.count(node)) return;

            measuring.insert(node);

            LayoutData data;
            data.left = getLeft(node);
            data.right = getRight(node);

            data.visual.value = getValue(node);
            data.visual.color = getColor(node);

            if (isTreap) {
                data.visual.priority = getPriority(node);
                data.visual.label = std::to_string(data.visual.value) + "\np:" + std::to_string(data.visual.priority);
                data.visual.square = true;
            } else {
                data.visual.label = std::to_string(data.visual.value);
                data.visual.circle = true;
            }

            CalculateSize(data.visual);

            // Сначала измеряем детей. Циклические/повторные ссылки
            // игнорируются, чтобы не зациклить построение раскладки.
            measure(data.left);
            measure(data.right);

            if (data.left == node || !layout.count(data.left)) data.left = nullptr;
            if (data.right == node || !layout.count(data.right)) data.right = nullptr;

            const float ownHalf = data.visual.width * 0.5f;
            const LayoutData* leftData = data.left ? &layout.at(data.left) : nullptr;
            const LayoutData* rightData = data.right ? &layout.at(data.right) : nullptr;

            if (leftData && rightData) {
                float separation = std::max((leftData->visual.width + rightData->visual.width) * 0.5f + NODE_GAP,
                                            CHILD_X_OFFSET * 2.0f);
                const std::size_t commonDepths = std::min(leftData->rightContour.size(), rightData->leftContour.size());

                for (std::size_t depth = 0; depth < commonDepths; ++depth) {
                    const float required = leftData->rightContour[depth] - rightData->leftContour[depth] + NODE_GAP;
                    separation = std::max(separation, required);
                }

                data.leftOffset = -separation * 0.5f;
                data.rightOffset = separation * 0.5f;
            } else if (leftData) {
                // Одиночный ребёнок всегда смещён влево. Смещение рассчитывается
                // с учётом размеров обоих узлов, чтобы ребро не проходило через
                // соседний узел на этом уровне.
                const float requiredOffset = (data.visual.width + leftData->visual.width) * 0.5f + NODE_GAP;
                data.leftOffset = -std::max(CHILD_X_OFFSET, requiredOffset);
            } else if (rightData) {
                // Одиночный ребёнок всегда смещён вправо.
                const float requiredOffset = (data.visual.width + rightData->visual.width) * 0.5f + NODE_GAP;
                data.rightOffset = std::max(CHILD_X_OFFSET, requiredOffset);
            }

            const std::size_t leftDepths = leftData ? leftData->leftContour.size() : 0;
            const std::size_t rightDepths = rightData ? rightData->leftContour.size() : 0;
            const std::size_t contourSize = 1 + std::max(leftDepths, rightDepths);

            data.leftContour.assign(contourSize, std::numeric_limits<float>::max());
            data.rightContour.assign(contourSize, std::numeric_limits<float>::lowest());

            data.leftContour[0] = -ownHalf;
            data.rightContour[0] = ownHalf;

            auto mergeChildContour = [&](const LayoutData* child, float offset) {
                if (child == nullptr) return;

                for (std::size_t depth = 0; depth < child->leftContour.size(); ++depth) {
                    const std::size_t targetDepth = depth + 1;
                    data.leftContour[targetDepth] = std::min(data.leftContour[targetDepth],
                                                             child->leftContour[depth] + offset);
                    data.rightContour[targetDepth] = std::max(data.rightContour[targetDepth],
                                                              child->rightContour[depth] + offset);
                }
            };

            mergeChildContour(leftData, data.leftOffset);
            mergeChildContour(rightData, data.rightOffset);

            layout.emplace(node, std::move(data));
            measuring.erase(node);
            measured.insert(node);
        };

        measure(root);
        if (!layout.count(root)) return;

        const std::size_t firstNode = nodes.size();
        std::unordered_map<Node*, int> indices;
        std::unordered_set<Node*> placed;

        std::function<void(Node*, float, int)> place = [&](Node* node, float x, int depth) {
            if (node == nullptr || !layout.count(node) || placed.count(node)) return;

            placed.insert(node);
            const LayoutData& data = layout.at(node);

            TreeVisualizer::VisualNode visual = data.visual;
            visual.x = x;
            visual.y = static_cast<float>(depth) * LEVEL_HEIGHT;

            const int index = static_cast<int>(nodes.size());
            nodes.push_back(std::move(visual));
            indices[node] = index;

            if (data.left) place(data.left, x + data.leftOffset, depth + 1);
            if (data.right) place(data.right, x + data.rightOffset, depth + 1);
        };

        place(root, 0.0f, 0);

        for (const auto& entry: indices) {
            Node* node = entry.first;
            const int parentIndex = entry.second;
            const LayoutData& data = layout.at(node);

            if (data.left && indices.count(data.left)) {
                edges.emplace_back(parentIndex, indices.at(data.left));
            }
            if (data.right && indices.count(data.right)) {
                edges.emplace_back(parentIndex, indices.at(data.right));
            }
        }

        ApplyTopLevelAngleLimit(nodes, edges, firstNode);
    }
} // namespace

// ============================================================
// ПОИСК УЗЛА
// ============================================================

void TreeVisualizer::SetFindTarget(const char* id, bool enabled, int value) {
    (void) id; // Параметр оставлен для совместимости с прежним интерфейсом.

    sharedFind.active = enabled;
    sharedFind.value = value;
    sharedFind.inputValue = value;
}

// ============================================================
// ОБЩАЯ ОТРИСОВКА
// ============================================================

void TreeVisualizer::DrawNodes(
    const std::vector<VisualNode>& nodes, const std::vector<std::pair<int, int> >& edges, const char* id,
    ClickCallback callback) {
    ViewState& state = viewStates[id];

    // Все поля Find используют одно значение. Можно ввести его над любым
    // деревом, а затем нажать Find — поиск включится сразу во всех деревьях.
    const std::string findSuffix = std::string("##") + id;
    ImGui::SetNextItemWidth(150.0f);
    ImGui::InputInt((std::string("Find value") + findSuffix).c_str(), &sharedFind.inputValue);
    ImGui::SameLine();

    if (ImGui::Button((std::string("Find") + findSuffix).c_str())) {
        sharedFind.value = sharedFind.inputValue;
        sharedFind.active = true;
    }

    ImGui::SameLine();
    if (ImGui::Button((std::string("Clear") + findSuffix).c_str())) {
        sharedFind.active = false;
    }

    bool findFound = false;
    if (sharedFind.active) {
        findFound = std::any_of(nodes.begin(), nodes.end(), [&](const VisualNode& node) {
            return node.value == sharedFind.value;
        });

        ImGui::SameLine();
        if (findFound) {
            ImGui::TextColored(ImVec4(0.20f, 0.85f, 0.45f, 1.0f), "Found");
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "Not found");
        }
    }

    ImGui::Separator();

    // После удаления последнего элемента холст всё равно остаётся на экране,
    // пока падающий узел не завершит анимацию.
    if (nodes.empty() && !state.deletionActive) {
        ImGui::TextDisabled("Tree is empty");
        return;
    }

    constexpr float DELETE_DURATION = 0.9f;
    constexpr float FALL_DISTANCE = 230.0f;

    std::vector<VisualNode> animatedNodes = nodes;
    float animationProgress = 0.0f;

    if (state.deletionActive) {
        state.deletionTime += ImGui::GetIO().DeltaTime;
        animationProgress = std::clamp(state.deletionTime / DELETE_DURATION, 0.0f, 1.0f);

        // Плавное замедление в конце движения.
        const float eased = animationProgress * animationProgress * (3.0f - 2.0f * animationProgress);

        for (VisualNode& node: animatedNodes) {
            const auto old = state.previousPositions.find(node.value);
            if (old == state.previousPositions.end()) continue;

            node.x = old->second.x + (node.x - old->second.x) * eased;
            node.y = old->second.y + (node.y - old->second.y) * eased;
        }

        if (animationProgress >= 1.0f) {
            state.deletionActive = false;
            state.previousPositions.clear();
        }
    }

    // В конце анимации уже используем обычную раскладку без смещений.
    const bool drawFallingNode = state.deletionActive;
    const float easedProgress = animationProgress * animationProgress * (3.0f - 2.0f * animationProgress);

    // Область дерева — отдельное дочернее окно ImGui с настоящими
    // горизонтальной и вертикальной полосами прокрутки.
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const float canvasHeight = std::max(120.0f, available.y - 28.0f);
    const std::string childId = std::string(id) + "_scroll_area";
    ImGui::BeginChild(childId.c_str(), ImVec2(0.0f, canvasHeight), true, ImGuiWindowFlags_HorizontalScrollbar);

    const ImVec2 viewportSize = ImGui::GetContentRegionAvail();
    const bool hovered = ImGui::IsWindowHovered();

    // Находим реальные границы дерева в координатах раскладки.
    float minX = 0.0f;
    float maxX = 0.0f;
    float minY = 0.0f;
    float maxY = 0.0f;
    if (!animatedNodes.empty()) {
        minX = maxX = animatedNodes.front().x;
        minY = maxY = animatedNodes.front().y;
        for (const VisualNode& node: animatedNodes) {
            minX = std::min(minX, node.x - node.width * 0.5f);
            maxX = std::max(maxX, node.x + node.width * 0.5f);
            minY = std::min(minY, node.y - node.height * 0.5f);
            maxY = std::max(maxY, node.y + node.height * 0.5f);
        }
    }

    constexpr float CONTENT_PADDING = 100.0f;
    const float treeWidth = std::max(1.0f, maxX - minX);
    const float treeHeight = std::max(1.0f, maxY - minY);

    // Размер невидимого содержимого больше окна просмотра, когда дерево
    // не помещается. ImGui автоматически показывает нужные полосы прокрутки.
    const float contentWidth = std::max(viewportSize.x, treeWidth * state.zoom + CONTENT_PADDING * 2.0f);
    const float contentHeight = std::max(viewportSize.y, treeHeight * state.zoom + CONTENT_PADDING * 2.0f);

    const ImVec2 contentStart = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("tree_canvas", ImVec2(contentWidth, contentHeight));
    ImDrawList* draw = ImGui::GetWindowDrawList();

    // Начало координат сдвигается так, чтобы дерево имело отступы,
    // а его полная область оставалась доступной через полосы прокрутки.
    const float extraX = std::max(0.0f, (contentWidth - treeWidth * state.zoom) * 0.5f);
    const float extraY = std::max(0.0f, (contentHeight - treeHeight * state.zoom) * 0.5f);

    // Масштабирование — Ctrl + колесо. Обычное колесо прокручивает
    // содержимое по вертикали, Shift + колесо — по горизонтали (ImGui).
    if (hovered && ImGui::GetIO().KeyCtrl) {
        const float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0.0f) {
            const float oldZoom = state.zoom;
            state.zoom = std::clamp(state.zoom * ((wheel > 0.0f) ? 1.1f : 0.9f), MIN_ZOOM, MAX_ZOOM);
            // Сохраняем точку под курсором при изменении масштаба.
            const ImVec2 mouse = ImGui::GetIO().MousePos;
            const float ratio = state.zoom / oldZoom;
            const float localX = mouse.x - contentStart.x;
            const float localY = mouse.y - contentStart.y;
            ImGui::SetScrollX(ImGui::GetScrollX() * ratio + localX * (ratio - 1.0f));
            ImGui::SetScrollY(ImGui::GetScrollY() * ratio + localY * (ratio - 1.0f));
        }
    }

    // Средняя кнопка мыши — дополнительное перемещение содержимого.
    if (hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
        const ImVec2 delta = ImGui::GetIO().MouseDelta;
        ImGui::SetScrollX(std::max(0.0f, ImGui::GetScrollX() - delta.x));
        ImGui::SetScrollY(std::max(0.0f, ImGui::GetScrollY() - delta.y));
    }

    auto screenPosition = [&](float x, float y) {
        return ImVec2(contentStart.x + extraX + (x - minX) * state.zoom,
                      contentStart.y + extraY + (y - minY) * state.zoom);
    };

    const ImVec2 clipMin = draw->GetClipRectMin();
    const ImVec2 clipMax = draw->GetClipRectMax();
    draw->PushClipRect(clipMin, clipMax, true);

    // --------------------------------------------------------
    // РЁБРА
    // --------------------------------------------------------
    for (const auto& edge: edges) {
        if (edge.first < 0 || edge.second < 0 || edge.first >= static_cast<int>(animatedNodes.size()) || edge.second >=
            static_cast<int>(animatedNodes.size())) continue;

        const VisualNode& parent = animatedNodes[edge.first];
        const VisualNode& child = animatedNodes[edge.second];

        // Прямая связь от границы родительского узла до границы ребёнка.
        // Для круглых узлов используем пересечение с окружностью, для
        // квадратных/прямоугольных — пересечение с ограничивающим прямоугольником.
        const ImVec2 parentCenter = screenPosition(parent.x, parent.y);
        const ImVec2 childCenter = screenPosition(child.x, child.y);

        const float dx = childCenter.x - parentCenter.x;
        const float dy = childCenter.y - parentCenter.y;
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length < 0.001f) continue;

        const float ux = dx / length;
        const float uy = dy / length;

        auto boundaryDistance = [&](const VisualNode& node, float dirX, float dirY) {
            const float halfW = node.width * state.zoom * 0.5f;
            const float halfH = node.height * state.zoom * 0.5f;

            if (node.circle) {
                return std::min(halfW, halfH);
            }

            const float tx = std::abs(dirX) > 0.0001f ? halfW / std::abs(dirX) : std::numeric_limits<float>::max();
            const float ty = std::abs(dirY) > 0.0001f ? halfH / std::abs(dirY) : std::numeric_limits<float>::max();
            return std::min(tx, ty);
        };

        const float parentEdge = boundaryDistance(parent, ux, uy);
        const float childEdge = boundaryDistance(child, -ux, -uy);

        const ImVec2 start(parentCenter.x + ux * parentEdge, parentCenter.y + uy * parentEdge);
        const ImVec2 end(childCenter.x - ux * childEdge, childCenter.y - uy * childEdge);

        const float thickness = std::max(1.0f, 1.6f * state.zoom);
        draw->AddLine(start, end, EDGE_COLOR, thickness);
    }

    // --------------------------------------------------------
    // ОБЩИЕ РАМКИ УЗЛОВ B-TREE
    // --------------------------------------------------------
    struct GroupBounds {
        ImVec2 min = ImVec2(0.0f, 0.0f);
        ImVec2 max = ImVec2(0.0f, 0.0f);
        bool initialized = false;
    };

    std::unordered_map<int, GroupBounds> groupBounds;
    for (const VisualNode& node: animatedNodes) {
        if (node.groupId < 0) continue;

        const ImVec2 center = screenPosition(node.x, node.y);
        const ImVec2 half(node.width * state.zoom * 0.5f, node.height * state.zoom * 0.5f);
        const ImVec2 nodeMin(center.x - half.x, center.y - half.y);
        const ImVec2 nodeMax(center.x + half.x, center.y + half.y);

        GroupBounds& bounds = groupBounds[node.groupId];
        if (!bounds.initialized) {
            bounds.min = nodeMin;
            bounds.max = nodeMax;
            bounds.initialized = true;
        } else {
            bounds.min.x = std::min(bounds.min.x, nodeMin.x);
            bounds.min.y = std::min(bounds.min.y, nodeMin.y);
            bounds.max.x = std::max(bounds.max.x, nodeMax.x);
            bounds.max.y = std::max(bounds.max.y, nodeMax.y);
        }
    }

    for (const auto& entry: groupBounds) {
        const GroupBounds& bounds = entry.second;
        draw->AddRect(ImVec2(bounds.min.x - 5.0f * state.zoom, bounds.min.y - 5.0f * state.zoom),
                      ImVec2(bounds.max.x + 5.0f * state.zoom, bounds.max.y + 5.0f * state.zoom), BORDER_COLOR,
                      5.0f * state.zoom, 0, 2.0f * state.zoom);
    }

    // Рисует узел в прежнем стиле. alpha используется только падающим узлом.
    auto drawNode = [&](const VisualNode& node, float alpha) {
        const ImVec2 center = screenPosition(node.x, node.y);
        const float width = node.width * state.zoom;
        const float height = node.height * state.zoom;
        const ImVec2 min(center.x - width * 0.5f, center.y - height * 0.5f);
        const ImVec2 max(center.x + width * 0.5f, center.y + height * 0.5f);

        ImU32 color = NORMAL_COLOR;
        if (node.color == 1) color = RED_COLOR;
        else if (node.color == 2) color = BLACK_COLOR;

        auto applyAlpha = [alpha](ImU32 source) {
            ImVec4 value = ImGui::ColorConvertU32ToFloat4(source);
            value.w *= alpha;
            return ImGui::ColorConvertFloat4ToU32(value);
        };

        const ImU32 fill = applyAlpha(color);
        const ImU32 border = applyAlpha(BORDER_COLOR);
        const ImU32 text = applyAlpha(TEXT_COLOR);

        if (node.circle) {
            const float radius = std::min(width, height) * 0.5f;
            draw->AddCircleFilled(center, radius, fill, 48);
            draw->AddCircle(center, radius, border, 48, std::max(1.0f, 1.5f * state.zoom));
        } else if (node.square) {
            draw->AddRectFilled(min, max, fill);
            draw->AddRect(min, max, border, 0.0f, 0, std::max(1.0f, 1.5f * state.zoom));
        } else {
            draw->AddRectFilled(min, max, fill, 8.0f * state.zoom);
            draw->AddRect(min, max, border, 8.0f * state.zoom, 0, std::max(1.0f, 1.5f * state.zoom));
        }

        const float fontSize = ImGui::GetFontSize() * state.zoom;
        const ImVec2 textSize = ImGui::CalcTextSize(node.label.c_str());
        draw->AddText(ImGui::GetFont(), fontSize,
                      ImVec2(center.x - textSize.x * state.zoom * 0.5f, center.y - textSize.y * state.zoom * 0.5f),
                      text, node.label.c_str());
    };

    // --------------------------------------------------------
    // АНИМАЦИЯ СМИНАЮЩЕГОСЯ ЛИСТА
    // --------------------------------------------------------
    auto drawFallingLeaf = [&](const VisualNode& node, float progress) {
        const float alpha = 1.0f - progress;

        // Сжатие и уменьшение листа.
        const float width = node.width * state.zoom * (1.0f - 0.25f * progress);
        const float height = node.height * state.zoom * (1.0f - 0.65f * progress);

        // Лист вращается во время падения.
        const float angle = 1.5f * progress;
        const float cs = std::cos(angle);
        const float sn = std::sin(angle);

        const ImVec2 center = screenPosition(state.fallingStart.x, state.fallingStart.y + FALL_DISTANCE * progress);

        ImU32 color = NORMAL_COLOR;
        if (node.color == 1) color = RED_COLOR;
        else if (node.color == 2) color = BLACK_COLOR;

        ImVec4 fillColor = ImGui::ColorConvertU32ToFloat4(color);
        fillColor.w *= alpha;

        ImVec4 borderColor = ImGui::ColorConvertU32ToFloat4(BORDER_COLOR);
        borderColor.w *= alpha;

        ImVec4 textColor = ImGui::ColorConvertU32ToFloat4(TEXT_COLOR);
        textColor.w *= alpha;

        const ImU32 fill = ImGui::ColorConvertFloat4ToU32(fillColor);
        const ImU32 border = ImGui::ColorConvertFloat4ToU32(borderColor);
        const ImU32 text = ImGui::ColorConvertFloat4ToU32(textColor);

        // Контур листа в локальных координатах.
        const ImVec2 shape[8] = {
            ImVec2(-0.50f, 0.00f), ImVec2(-0.25f, -0.30f), ImVec2(0.00f, -0.43f), ImVec2(0.28f, -0.28f),
            ImVec2(0.50f, 0.00f), ImVec2(0.28f, 0.28f), ImVec2(0.00f, 0.43f), ImVec2(-0.25f, 0.30f)
        };

        ImVec2 points[8];

        // Применяем сжатие и вращение к каждой точке.
        for (int i = 0; i < 8; ++i) {
            const float x = shape[i].x * width;
            const float y = shape[i].y * height;

            points[i] = ImVec2(center.x + x * cs - y * sn, center.y + x * sn + y * cs);
        }

        // Заливка и контур листа.
        draw->AddConvexPolyFilled(points, 8, fill);

        for (int i = 0; i < 8; ++i) {
            draw->AddLine(points[i], points[(i + 1) % 8], border, std::max(1.0f, 1.5f * state.zoom));
        }

        // Центральная складка листа.
        const ImVec2 creaseStart(center.x - width * 0.35f * cs, center.y - width * 0.35f * sn);

        const ImVec2 creaseEnd(center.x + width * 0.35f * cs, center.y + width * 0.35f * sn);

        draw->AddLine(creaseStart, creaseEnd, border, std::max(1.0f, state.zoom));

        // Значение узла постепенно исчезает.
        const float fontSize = ImGui::GetFontSize() * state.zoom * (1.0f - 0.25f * progress);

        const ImVec2 textSize = ImGui::CalcTextSize(node.label.c_str());

        draw->AddText(ImGui::GetFont(), fontSize,
                      ImVec2(center.x - textSize.x * state.zoom * 0.5f, center.y - textSize.y * state.zoom * 0.5f),
                      text, node.label.c_str());
    };

    // --------------------------------------------------------
    // УЗЛЫ
    // --------------------------------------------------------
    int clickedValue = 0;
    bool clicked = false;
    const ImVec2 mouse = ImGui::GetIO().MousePos;

    for (const VisualNode& node: animatedNodes) {
        drawNode(node, 1.0f);

        // Зелёная стрелка показывает найденное значение.
        // Работает для всех типов деревьев, в том числе для отдельных ключей B-tree.
        if (sharedFind.active && node.value == sharedFind.value) {
            const ImVec2 center = screenPosition(node.x, node.y);
            const float halfHeight = node.height * state.zoom * 0.5f;
            const float tipY = center.y - halfHeight - 5.0f;
            const float shaftTopY = tipY - 43.0f;
            const ImU32 findColor = IM_COL32(70, 220, 125, 255);

            draw->AddLine(ImVec2(center.x, shaftTopY), ImVec2(center.x, tipY - 2.0f), findColor, 3.5f);

            const ImVec2 arrowHead[3] = {
                ImVec2(center.x, tipY + 1.0f), ImVec2(center.x - 8.0f, tipY - 12.0f),
                ImVec2(center.x + 8.0f, tipY - 12.0f)
            };
            draw->AddConvexPolyFilled(arrowHead, 3, findColor);

            const float halfWidth = node.width * state.zoom * 0.5f;
            draw->AddRect(ImVec2(center.x - halfWidth - 4.0f, center.y - halfHeight - 4.0f),
                          ImVec2(center.x + halfWidth + 4.0f, center.y + halfHeight + 4.0f), findColor, 7.0f, 0, 2.5f);
        }

        // Во время анимации блокируем повторное удаление.
        if (state.deletionActive || !hovered || !ImGui::IsMouseClicked(ImGuiMouseButton_Left)) continue;

        const ImVec2 center = screenPosition(node.x, node.y);
        const float width = node.width * state.zoom;
        const float height = node.height * state.zoom;
        const ImVec2 min(center.x - width * 0.5f, center.y - height * 0.5f);
        const ImVec2 max(center.x + width * 0.5f, center.y + height * 0.5f);

        if (mouse.x >= min.x && mouse.x <= max.x && mouse.y >= min.y && mouse.y <= max.y) {
            clicked = true;
            clickedValue = node.value;

            // Сохраняем старые координаты до того, как callback изменит дерево.
            state.previousPositions.clear();
            for (const VisualNode& oldNode: nodes)
                state.previousPositions[oldNode.value] = ImVec2(oldNode.x, oldNode.y);

            state.fallingNode = node;
            state.fallingStart = ImVec2(node.x, node.y);
            state.deletionTime = 0.0f;
            state.deletionActive = true;
            break;
        }
    }

    // Сминающийся лист падает вниз.
    if (drawFallingNode) {
        drawFallingLeaf(state.fallingNode, easedProgress);
    }

    draw->PopClipRect();

    if (clicked && callback) callback(clickedValue);

    ImGui::EndChild();
    ImGui::TextDisabled(
        "Zoom: %.0f%% | Wheel: vertical scroll | Shift + wheel: horizontal scroll | Ctrl + wheel: zoom | Click node: delete",
        state.zoom * 100.0f);
}

// ============================================================
// AVL
// ============================================================

void TreeVisualizer::Draw(avl& tree, const char* id, ClickCallback callback) {
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int> > edges;

    BuildBinaryLayout(tree.root, nodes, edges, [](auto* node) { return node->left; },
                      [](auto* node) { return node->right; }, [](auto* node) { return node->val; },
                      [](auto*) { return 0; }, [](auto*) { return -1; }, false);

    DrawNodes(nodes, edges, id, callback);
}

// ============================================================
// RED-BLACK TREE
// ============================================================

void TreeVisualizer::Draw(red_black& tree, const char* id, ClickCallback callback) {
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int> > edges;

    BuildBinaryLayout(tree.root, nodes, edges, [](auto* node) { return node->left; },
                      [](auto* node) { return node->right; }, [](auto* node) { return node->val; }, [](auto* node) {
                          return node->color == red_black::red ? 1 : 2;
                      }, [](auto*) { return -1; }, false);

    DrawNodes(nodes, edges, id, callback);
}

// ============================================================
// SPLAY
// ============================================================

void TreeVisualizer::Draw(splay& tree, const char* id, ClickCallback callback) {
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int> > edges;

    BuildBinaryLayout(tree.root, nodes, edges, [](auto* node) { return node->left; },
                      [](auto* node) { return node->right; }, [](auto* node) { return node->val; },
                      [](auto*) { return 0; }, [](auto*) { return -1; }, false);

    DrawNodes(nodes, edges, id, callback);
}

// ============================================================
// TREAP
// ============================================================

void TreeVisualizer::Draw(dek& tree, const char* id, ClickCallback callback) {
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int> > edges;

    BuildBinaryLayout(tree.root, nodes, edges, [](auto* node) { return node->left; },
                      [](auto* node) { return node->right; }, [](auto* node) { return node->val; },
                      [](auto*) { return 0; }, [](auto* node) { return node->priority; }, true);

    DrawNodes(nodes, edges, id, callback);
}

// ============================================================
// B-TREE
// ============================================================

void TreeVisualizer::Draw(b& tree, const char* id, ClickCallback callback) {
    using Node = b::Node;

    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int> > edges;

    std::unordered_set<Node*> visited;
    std::unordered_map<Node*, float> subtreeWidths;
    std::unordered_map<Node*, float> groupCenters;
    std::unordered_map<Node*, std::vector<int> > groupIndices;

    constexpr float KEY_GAP = 2.0f;

    // --------------------------------------------------------
    // РАСЧЁТ ШИРИНЫ ПОДДЕРЕВЬЕВ
    // --------------------------------------------------------

    std::function<float(Node*)> measure = [&](Node* node) ->float {
        if (node == nullptr || visited.count(node)) return 0.0f;

        visited.insert(node);

        float ownWidth = 0.0f;

        for (int key: node->keys) {
            VisualNode visual;
            visual.value = key;
            visual.label = std::to_string(key);
            visual.square = true;

            CalculateSize(visual);

            const float side = std::max(48.0f, visual.width);
            ownWidth += side;
        }

        if (!node->keys.empty()) {
            ownWidth += static_cast<float>(node->keys.size() - 1) * KEY_GAP;
        }

        float childrenWidth = 0.0f;

        for (Node* child: node->children) childrenWidth += measure(child);

        if (node->children.size() > 1) {
            childrenWidth += static_cast<float>(node->children.size() - 1) * NODE_GAP;
        }

        const float result = std::max(ownWidth, childrenWidth);
        subtreeWidths[node] = result;

        return result;
    };

    measure(tree.root);
    visited.clear();

    // --------------------------------------------------------
    // РАЗМЕЩЕНИЕ КЛЮЧЕЙ И ДЕТЕЙ
    // --------------------------------------------------------

    const std::size_t firstNode = nodes.size();
    int nextGroupId = 0;

    std::function<void(Node*, float, int)> place = [&](Node* node, float startX, int depth) {
        if (node == nullptr || visited.count(node)) return;

        visited.insert(node);

        const float totalWidth = subtreeWidths[node];

        float ownWidth = 0.0f;
        std::vector<float> keyWidths;

        for (int key: node->keys) {
            VisualNode visual;
            visual.value = key;
            visual.label = std::to_string(key);
            visual.square = true;

            CalculateSize(visual);

            const float side = std::max(48.0f, visual.width);
            keyWidths.push_back(side);
            ownWidth += side;
        }

        if (!node->keys.empty()) {
            ownWidth += static_cast<float>(node->keys.size() - 1) * KEY_GAP;
        }

        float childWidth = 0.0f;

        for (Node* child: node->children) childWidth += subtreeWidths[child];

        if (node->children.size() > 1) {
            childWidth += static_cast<float>(node->children.size() - 1) * NODE_GAP;
        }

        float childX = startX + (totalWidth - childWidth) * 0.5f;

        for (Node* child: node->children) {
            place(child, childX, depth + 1);
            childX += subtreeWidths[child] + NODE_GAP;
        }

        // Все ключи текущего B-tree Node получают общий groupId.
        const int groupId = nextGroupId++;

        float keyX = startX + (totalWidth - ownWidth) * 0.5f;
        std::vector<int> indices;

        for (std::size_t i = 0; i < node->keys.size(); ++i) {
            VisualNode visual;

            visual.value = node->keys[i];
            visual.label = std::to_string(node->keys[i]);
            visual.square = true;
            visual.groupId = groupId;

            CalculateSize(visual);

            const float side = keyWidths[i];

            visual.width = side;
            visual.height = side;
            visual.x = keyX + side * 0.5f;
            visual.y = static_cast<float>(depth) * LEVEL_HEIGHT;

            indices.push_back(static_cast<int>(nodes.size()));
            nodes.push_back(visual);

            keyX += side + KEY_GAP;
        }

        groupIndices[node] = indices;

        if (!indices.empty()) {
            const float first = nodes[indices.front()].x;
            const float last = nodes[indices.back()].x;
            groupCenters[node] = (first + last) * 0.5f;
        }
    };

    if (tree.root != nullptr) place(tree.root, 0.0f, 0);

    // --------------------------------------------------------
    // СВЯЗИ МЕЖДУ УЗЛАМИ B-TREE
    // --------------------------------------------------------

    std::function<void(Node*)> makeEdges = [&](Node* node) {
        if (node == nullptr || !groupCenters.count(node)) return;

        for (Node* child: node->children) {
            if (child == nullptr || !groupCenters.count(child)) continue;

            const std::vector<int>& parentIndices = groupIndices[node];
            const std::vector<int>& childIndices = groupIndices[child];

            if (parentIndices.empty() || childIndices.empty()) continue;

            const int parentIndex = parentIndices[parentIndices.size() / 2];

            const int childIndex = childIndices[childIndices.size() / 2];

            edges.emplace_back(parentIndex, childIndex);
            makeEdges(child);
        }
    };

    makeEdges(tree.root);

    // Центрируем B-tree относительно холста.
    if (!nodes.empty() && tree.root != nullptr) {
        const float totalWidth = subtreeWidths[tree.root];

        for (auto& node: nodes) node.x -= totalWidth * 0.5f;
    }

    ApplyTopLevelAngleLimit(nodes, edges, firstNode);

    DrawNodes(nodes, edges, id, callback);
}
