#include "tree_visualizer.h"
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {
    struct ViewState {
        float zoom = 1.0f;
        ImVec2 pan = ImVec2(0.0f, 0.0f);
        bool hasFittedLayout = false;
        float fittedMinX = 0.0f;
        float fittedMaxX = 0.0f;
        float fittedMinY = 0.0f;
        float fittedMaxY = 0.0f;

        // Состояние анимации удаления.
        bool deletionActive = false;
        float deletionTime = 0.0f;
        TreeVisualizer::VisualNode fallingNode;
        ImVec2 fallingStart = ImVec2(0.0f, 0.0f);
        std::unordered_map<int, ImVec2> previousPositions;
    };

    std::unordered_map<std::string, ViewState> viewStates;

    // Общий поиск для всех пяти деревьев.
    struct SharedFindState {
        bool active = false;
        int value = 0;
        int inputValue = 0;
    };

    SharedFindState sharedFind;

    constexpr float PADDING_X = 10.0f;
    constexpr float PADDING_Y = 7.0f;
    constexpr float NODE_GAP = 36.0f;
    constexpr float VERTICAL_GAP = 58.0f;
    constexpr float KEY_GAP = 10.0f;
    constexpr float MIN_SQUARE_SIDE = 48.0f;

    constexpr float MIN_ZOOM = 0.05f;
    constexpr float MAX_ZOOM = 2.5f;

    const ImU32 TEXT_COLOR = IM_COL32(245, 245, 245, 255);
    const ImU32 EDGE_COLOR = IM_COL32(130, 145, 165, 255);
    const ImU32 NORMAL_COLOR = IM_COL32(55, 65, 81, 255);
    const ImU32 RED_COLOR = IM_COL32(190, 55, 55, 255);
    const ImU32 BLACK_COLOR = IM_COL32(35, 35, 40, 255);
    const ImU32 BORDER_COLOR = IM_COL32(190, 200, 215, 255);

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

    // -----------------------------------------------------------------
    // БИНАРНАЯ РАСКЛАДКА
    // -----------------------------------------------------------------
    // Листья располагаются слева направо в порядке обхода. Каждый внутренний
    // узел ставится посередине между корнями левого и правого поддеревьев.
    // Если ребёнок только один, он располагается строго под родителем.
    // Интервалы поддеревьев не пересекаются, а одинаковые ветви зеркальны.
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
            float x = 0.0f;
        };

        std::unordered_map<Node*, LayoutData> layout;
        std::unordered_set<Node*> measuring;
        std::unordered_set<Node*> measured;
        float maxNodeWidth = MIN_SQUARE_SIDE;
        float maxNodeHeight = MIN_SQUARE_SIDE;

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
            maxNodeWidth = std::max(maxNodeWidth, data.visual.width);
            maxNodeHeight = std::max(maxNodeHeight, data.visual.height);

            measure(data.left);
            measure(data.right);

            if (data.left == node || !layout.count(data.left)) data.left = nullptr;
            if (data.right == node || data.right == data.left || !layout.count(data.right)) {
                data.right = nullptr;
            }

            layout.emplace(node, std::move(data));
            measuring.erase(node);
            measured.insert(node);
        };

        measure(root);
        if (!layout.count(root)) return;

        // Равный шаг листьев больше максимальной ширины любого узла.
        // Увеличенный интервал между листьями.
        // Учитываем ширину самого большого узла и дополнительный отступ.
        // Равный шаг листьев больше максимальной ширины любого узла.
        const float leafStep = maxNodeWidth + NODE_GAP;
        float nextLeafX = 0.0f;
        std::unordered_set<Node*> positioned;
        // Раскладка по контурам поддеревьев.
        // Контуры хранят минимальную и максимальную координату узлов
        // на каждом уровне относительно корня поддерева.
        struct Contours {
            std::vector<float> left;
            std::vector<float> right;
            std::vector<Node*> subtree;
        };

        const float halfWidth = maxNodeWidth * 0.5f;
        const float minDistance = maxNodeWidth + NODE_GAP;
        const float singleChildOffset = minDistance * 0.35f;

        // Сдвигает всё поддерево целиком.
        auto shiftSubtree = [&](const std::vector<Node*>& subtree, float dx) {
            for (Node* current: subtree) {
                layout.at(current).x += dx;
            }
        };

        std::function<Contours(Node*)> assignX = [&](Node* node) ->Contours {
            Contours result;

            if (node == nullptr || !layout.count(node)) {
                return result;
            }

            LayoutData& data = layout.at(node);

            // Сначала рассчитываем дочерние поддеревья.
            Contours leftResult;
            Contours rightResult;

            if (data.left) {
                leftResult = assignX(data.left);
            }

            if (data.right) {
                rightResult = assignX(data.right);
            }

            // Если есть оба ребёнка, подбираем минимальное расстояние
            // между поддеревьями по всем их общим уровням.
            if (data.left && data.right) {
                float distance = minDistance;

                const std::size_t commonLevels = std::min(leftResult.right.size(), rightResult.left.size());

                for (std::size_t depth = 0; depth < commonLevels; ++depth) {
                    const float required = leftResult.right[depth] - rightResult.left[depth] + NODE_GAP;

                    distance = std::max(distance, required);
                }

                // Зеркально раздвигаем левую и правую ветви.
                const float leftShift = -distance * 0.5f;
                const float rightShift = distance * 0.5f;

                shiftSubtree(leftResult.subtree, leftShift);
                shiftSubtree(rightResult.subtree, rightShift);

                // Корректируем контуры после сдвига.
                for (float& x: leftResult.left) x += leftShift;
                for (float& x: leftResult.right) x += leftShift;

                for (float& x: rightResult.left) x += rightShift;
                for (float& x: rightResult.right) x += rightShift;

                // Родитель находится точно посередине между детьми.
                data.x = 0.0f;

            } else if (data.left) {
                // Один левый ребёнок: родитель смещён вправо.
                shiftSubtree(leftResult.subtree, -singleChildOffset);

                for (float& x: leftResult.left) x -= singleChildOffset;
                for (float& x: leftResult.right) x -= singleChildOffset;

                data.x = 0.0f;

            } else if (data.right) {
                // Один правый ребёнок: родитель смещён влево.
                shiftSubtree(rightResult.subtree, singleChildOffset);

                for (float& x: rightResult.left) x += singleChildOffset;
                for (float& x: rightResult.right) x += singleChildOffset;

                data.x = 0.0f;

            } else {
                // Лист.
                data.x = 0.0f;
            }

            // Формируем контуры текущего поддерева.
            result.left.push_back(-halfWidth);
            result.right.push_back(halfWidth);

            auto mergeContours = [&](const Contours& child) {
                for (std::size_t depth = 0; depth < child.left.size(); ++depth) {
                    const std::size_t targetDepth = depth + 1;

                    if (result.left.size() <= targetDepth) {
                        result.left.push_back(child.left[depth]);
                        result.right.push_back(child.right[depth]);
                    } else {
                        result.left[targetDepth] = std::min(result.left[targetDepth], child.left[depth]);

                        result.right[targetDepth] = std::max(result.right[targetDepth], child.right[depth]);
                    }
                }
            };

            if (data.left) mergeContours(leftResult);
            if (data.right) mergeContours(rightResult);

            // Сохраняем все узлы поддерева для последующих сдвигов.
            result.subtree.push_back(node);

            result.subtree.insert(result.subtree.end(), leftResult.subtree.begin(), leftResult.subtree.end());

            result.subtree.insert(result.subtree.end(), rightResult.subtree.begin(), rightResult.subtree.end());

            return result;
        };

        assignX(root);
        const float rootX = layout.at(root).x;
        const float levelHeight = maxNodeHeight + VERTICAL_GAP;

        std::unordered_map<Node*, int> indices;
        std::unordered_set<Node*> emitted;
        std::function<void(Node*, int)> emit = [&](Node* node, int depth) {
            if (node == nullptr || !layout.count(node) || emitted.count(node)) return;
            emitted.insert(node);

            const LayoutData& data = layout.at(node);
            TreeVisualizer::VisualNode visual = data.visual;
            visual.x = data.x - rootX;
            visual.y = static_cast<float>(depth) * levelHeight;

            const int parentIndex = static_cast<int>(nodes.size());
            nodes.push_back(std::move(visual));
            indices[node] = parentIndex;

            if (data.left) {
                emit(data.left, depth + 1);
                if (indices.count(data.left)) edges.emplace_back(parentIndex, indices.at(data.left));
            }
            if (data.right) {
                emit(data.right, depth + 1);
                if (indices.count(data.right)) edges.emplace_back(parentIndex, indices.at(data.right));
            }
        };

        emit(root, 0);
    }
} //namespace

// -----------------------------------------------------------------
// B-TREE РАСКЛАДКА
// -----------------------------------------------------------------
void TreeVisualizer::BuildBTreeLayout(
    b& tree, std::vector<VisualNode>& nodes, std::vector<std::pair<int, int> >& edges) {
    using Node = b::Node;
    if (tree.root == nullptr) return;

    struct LayoutData {
        std::vector<float> keyWidths;
        std::vector<Node*> children;
        float groupWidth = 0.0f;
        float x = 0.0f;
    };

    std::unordered_map<Node*, LayoutData> layout;
    std::unordered_set<Node*> measuring;
    std::unordered_set<Node*> measured;
    float maxGroupWidth = MIN_SQUARE_SIDE;
    float maxNodeHeight = MIN_SQUARE_SIDE;

    std::function<void(Node*)> measure = [&](Node* node) {
        if (node == nullptr || measured.count(node) || measuring.count(node)) return;
        measuring.insert(node);

        LayoutData data;
        for (int key: node->keys) {
            TreeVisualizer::VisualNode visual;
            visual.value = key;
            visual.label = std::to_string(key);
            visual.square = true;
            CalculateSize(visual);

            const float side = std::max(MIN_SQUARE_SIDE, visual.width);
            data.keyWidths.push_back(side);
            data.groupWidth += side;
            maxNodeHeight = std::max(maxNodeHeight, side);
        }

        if (!data.keyWidths.empty()) {
            data.groupWidth += static_cast<float>(data.keyWidths.size() - 1) * KEY_GAP;
        }
        maxGroupWidth = std::max(maxGroupWidth, data.groupWidth);

        for (Node* child: node->children) {
            if (child == nullptr || child == node || measuring.count(child)) continue;
            measure(child);
            if (layout.count(child) && std::find(data.children.begin(), data.children.end(), child) == data.children.
                end()) {
                data.children.push_back(child);
            }
        }

        layout.emplace(node, std::move(data));
        measuring.erase(node);
        measured.insert(node);
    };

    measure(tree.root);
    if (!layout.count(tree.root)) return;

    const float leafStep = maxGroupWidth + NODE_GAP;
    float nextLeafX = 0.0f;
    std::unordered_set<Node*> positioned;
    std::function<void(Node*)> assignX = [&](Node* node) {
        if (node == nullptr || !layout.count(node) || positioned.count(node)) return;
        positioned.insert(node);

        LayoutData& data = layout.at(node);
        for (Node* child: data.children) assignX(child);

        if (data.children.empty()) {
            data.x = nextLeafX;
            nextLeafX += leafStep;
        } else if (data.children.size() == 1) {
            data.x = layout.at(data.children.front()).x;
        } else {
            data.x = (layout.at(data.children.front()).x + layout.at(data.children.back()).x) * 0.5f;
        }
    };

    assignX(tree.root);
    const float rootX = layout.at(tree.root).x;
    const float levelHeight = maxNodeHeight + VERTICAL_GAP;

    int nextGroupId = 0;
    std::unordered_set<Node*> emitted;
    std::unordered_map<Node*, std::vector<int> > groupIndices;

    std::function<void(Node*, int)> emit = [&](Node* node, int depth) {
        if (node == nullptr || !layout.count(node) || emitted.count(node)) return;
        emitted.insert(node);

        const LayoutData& data = layout.at(node);
        const int groupId = nextGroupId++;
        std::vector<int>& parentIndices = groupIndices[node];
        float keyX = data.x - rootX - data.groupWidth * 0.5f;

        for (std::size_t i = 0; i < node->keys.size(); ++i) {
            TreeVisualizer::VisualNode visual;
            visual.value = node->keys[i];
            visual.label = std::to_string(node->keys[i]);
            visual.square = true;
            visual.groupId = groupId;
            CalculateSize(visual);

            const float side = data.keyWidths[i];
            visual.width = side;
            visual.height = side;
            visual.x = keyX + side * 0.5f;
            visual.y = static_cast<float>(depth) * levelHeight;

            parentIndices.push_back(static_cast<int>(nodes.size()));
            nodes.push_back(std::move(visual));
            keyX += side + KEY_GAP;
        }

        for (std::size_t i = 0; i < data.children.size(); ++i) {
            Node* child = data.children[i];
            emit(child, depth + 1);

            const auto childIt = groupIndices.find(child);
            if (parentIndices.empty() || childIt == groupIndices.end() || childIt->second.empty()) continue;

            const std::size_t parentKey = std::min(i, parentIndices.size() - 1);
            const int childKey = childIt->second[childIt->second.size() / 2];
            edges.emplace_back(parentIndices[parentKey], childKey);
        }
    };

    emit(tree.root, 0);
}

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
                      [](auto* node) { return node->right; }, [](auto* node) { return node->val; },
                      [](auto* node) { return node->color == red_black::red ? 1 : 2; }, [](auto*) { return -1; },
                      false);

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
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int> > edges;

    BuildBTreeLayout(tree, nodes, edges);
    DrawNodes(nodes, edges, id, callback);
}
