#include "tree_visualizer.h"
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {
    struct ViewState {
        float zoom = 1.0f;
        ImVec2 pan = ImVec2(0.0f, 0.0f);

        // Состояние анимации удаления. Координаты хранятся в координатах дерева,
        // поэтому анимация сохраняет совместимость с масштабированием и панорамой.
        bool deletionActive = false;
        float deletionTime = 0.0f;
        TreeVisualizer::VisualNode fallingNode;
        ImVec2 fallingStart = ImVec2(0.0f, 0.0f);
        std::unordered_map<int, ImVec2> previousPositions;
    };

    std::unordered_map<std::string, ViewState> viewStates;

    constexpr float PADDING_X = 15.0f;
    constexpr float PADDING_Y = 10.0f;

    constexpr float NODE_GAP = 32.0f;
    constexpr float LEVEL_HEIGHT = 115.0f;

    constexpr float MIN_ZOOM = 0.3f;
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

    // Общий обход для AVL, Red-Black, Splay и Treap.
    // Доступ к конкретным полям Node передаётся через getter-функции.
    template <typename Node, typename GetLeft, typename GetRight, typename GetValue, typename GetColor, typename
        GetPriority>
    void BuildBinaryLayout(
        Node* root, std::vector<TreeVisualizer::VisualNode>& nodes, std::vector<std::pair<int, int> >& edges,
        GetLeft getLeft, GetRight getRight, GetValue getValue, GetColor getColor, GetPriority getPriority,
        bool isTreap) {
        std::unordered_set<Node*> visited;
        std::unordered_map<Node*, int> indices;

        float currentX = 0.0f;

        // In-order обход сохраняет порядок ключей слева направо.
        std::function<void(Node*, int)> dfs = [&](Node* node, int depth) {
            if (node == nullptr || visited.count(node)) return;

            visited.insert(node);

            dfs(getLeft(node), depth + 1);

            TreeVisualizer::VisualNode visual;
            visual.value = getValue(node);
            visual.color = getColor(node);

            if (isTreap) {
                visual.priority = getPriority(node);
                visual.label = std::to_string(visual.value) + "\np:" + std::to_string(visual.priority);
                visual.square = true;
            } else {
                visual.label = std::to_string(visual.value);
                visual.circle = true;
            }

            visual.y = static_cast<float>(depth) * LEVEL_HEIGHT;

            CalculateSize(visual);

            visual.x = currentX + visual.width * 0.5f;
            currentX += visual.width + NODE_GAP;

            const int index = static_cast<int>(nodes.size());
            nodes.push_back(visual);
            indices[node] = index;

            dfs(getRight(node), depth + 1);
        };

        dfs(root, 0);

        // Создаём связи после того, как индексы всех узлов известны.
        std::function<void(Node*)> makeEdges = [&](Node* node) {
            if (node == nullptr || !visited.count(node)) return;

            const int parentIndex = indices[node];

            Node* left = getLeft(node);
            Node* right = getRight(node);

            if (left != nullptr && indices.count(left)) {
                edges.emplace_back(parentIndex, indices[left]);
                makeEdges(left);
            }

            if (right != nullptr && indices.count(right)) {
                edges.emplace_back(parentIndex, indices[right]);
                makeEdges(right);
            }
        };

        makeEdges(root);

        // Центрируем дерево относительно начала координат холста.
        if (!nodes.empty()) {
            const float totalWidth = currentX - NODE_GAP;

            for (auto& node: nodes) node.x -= totalWidth * 0.5f;
        }
    }
} // namespace

// ============================================================
// ОБЩАЯ ОТРИСОВКА
// ============================================================

void TreeVisualizer::DrawNodes(
    const std::vector<VisualNode>& nodes, const std::vector<std::pair<int, int> >& edges, const char* id,
    ClickCallback callback) {
    ViewState& state = viewStates[id];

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

    // Холст занимает всё доступное пространство родительского окна.
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const float canvasWidth = std::max(1.0f, available.x);
    const float canvasHeight = std::max(120.0f, available.y - 28.0f);
    const ImVec2 canvasSize(canvasWidth, canvasHeight);

    ImGui::InvisibleButton(id, canvasSize);

    const ImVec2 canvasPos = ImGui::GetItemRectMin();
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    // Масштабирование колёсиком относительно положения курсора.
    if (hovered) {
        const float wheel = ImGui::GetIO().MouseWheel;

        if (wheel != 0.0f) {
            const float oldZoom = state.zoom;
            state.zoom *= (wheel > 0.0f) ? 1.1f : 0.9f;
            state.zoom = std::clamp(state.zoom, MIN_ZOOM, MAX_ZOOM);

            const ImVec2 mouse = ImGui::GetIO().MousePos;
            const float ratio = state.zoom / oldZoom;
            const float originX = canvasPos.x + canvasWidth * 0.5f;
            const float originY = canvasPos.y + 60.0f;

            state.pan.x = mouse.x - originX - (mouse.x - originX - state.pan.x) * ratio;
            state.pan.y = mouse.y - originY - (mouse.y - originY - state.pan.y) * ratio;
        }

        // Перемещение средней кнопкой мыши.
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
            const ImVec2 delta = ImGui::GetIO().MouseDelta;
            state.pan.x += delta.x;
            state.pan.y += delta.y;
        }
    }

    auto screenPosition = [&](float x, float y) {
        return ImVec2(canvasPos.x + canvasWidth * 0.5f + state.pan.x + x * state.zoom,
                      canvasPos.y + 60.0f + state.pan.y + y * state.zoom);
    };

    draw->PushClipRect(canvasPos, ImVec2(canvasPos.x + canvasWidth, canvasPos.y + canvasHeight), true);

    // --------------------------------------------------------
    // РЁБРА
    // --------------------------------------------------------
    for (const auto& edge: edges) {
        if (edge.first < 0 || edge.second < 0 || edge.first >= static_cast<int>(animatedNodes.size()) || edge.second >=
            static_cast<int>(animatedNodes.size())) continue;

        const VisualNode& parent = animatedNodes[edge.first];
        const VisualNode& child = animatedNodes[edge.second];
        draw->AddLine(screenPosition(parent.x, parent.y), screenPosition(child.x, child.y), EDGE_COLOR,
                      std::max(1.0f, 2.0f * state.zoom));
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

    ImGui::SetCursorScreenPos(ImVec2(canvasPos.x, canvasPos.y + canvasHeight + 5.0f));
    ImGui::TextDisabled("Zoom: %.0f%% | Wheel: zoom | Middle mouse: move | Click node: delete", state.zoom * 100.0f);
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

    DrawNodes(nodes, edges, id, callback);
}
