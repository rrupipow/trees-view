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

    // ------------------------------------------------------------
    // РАЗМЕРЫ УЗЛОВ
    // ------------------------------------------------------------

    void CalculateSize(TreeVisualizer::VisualNode& node) {
        ImVec2 textSize = ImGui::CalcTextSize(node.label.c_str());

        node.width = textSize.x + PADDING_X * 2.0f;
        node.height = textSize.y + PADDING_Y * 2.0f;

        if (node.square || node.circle) {
            float side = std::max(node.width, node.height);
            node.width = side;
            node.height = side;
        }
    }

    // ------------------------------------------------------------
    // ПОСТРОЕНИЕ БИНАРНОГО ДЕРЕВА
    // ------------------------------------------------------------

    template <typename Node, typename GetLeft, typename GetRight, typename GetValue, typename GetColor, typename
        GetPriority>
    void BuildBinaryLayout(
        Node* root, std::vector<TreeVisualizer::VisualNode>& nodes, std::vector<std::pair<int, int> >& edges,
        GetLeft getLeft, GetRight getRight, GetValue getValue, GetColor getColor, GetPriority getPriority, bool treap) {
        using VisualNode = TreeVisualizer::VisualNode;

        struct Layout {
            std::vector<VisualNode> nodes;
            std::vector<std::pair<int, int> > edges;

            // Контуры дерева по уровням.
            std::vector<float> leftContour;
            std::vector<float> rightContour;
        };

        std::unordered_set<Node*> visited;

        std::function<Layout(Node*)> build = [&](Node* current) ->Layout {
            Layout result;

            if (current == nullptr || visited.count(current)) {
                return result;
            }

            visited.insert(current);

            Layout left = build(getLeft(current));
            Layout right = build(getRight(current));

            VisualNode visual;

            visual.value = getValue(current);
            visual.color = getColor(current);

            if (treap) {
                visual.priority = getPriority(current);
                visual.label = std::to_string(visual.value) + "\np:" + std::to_string(visual.priority);

                visual.square = true;
            } else {
                visual.label = std::to_string(visual.value);
                visual.circle = true;
            }

            CalculateSize(visual);

            visual.x = 0.0f;
            visual.y = 0.0f;

            result.nodes.push_back(visual);

            // ----------------------------------------------------
            // СМЕЩЕНИЕ ДЕТЕЙ
            // ----------------------------------------------------

            float offset = 0.0f;

            if (!left.nodes.empty() && !right.nodes.empty()) {
                // Находим минимальное расстояние между контурами
                // левого и правого поддеревьев.

                size_t commonLevels = std::min(left.rightContour.size(), right.leftContour.size());

                for (size_t i = 0; i < commonLevels; ++i) {
                    float required = (left.rightContour[i] - right.leftContour[i] + NODE_GAP) / 2.0f;

                    offset = std::max(offset, required);
                }

                offset = std::max(offset, NODE_GAP);
            } else if (!left.nodes.empty()) {
                // Только левый ребёнок.
                // Учитываем ширину обоих узлов.
                offset = (visual.width + left.nodes.front().width) / 2.0f + NODE_GAP;
            } else if (!right.nodes.empty()) {
                // Только правый ребёнок.
                offset = (visual.width + right.nodes.front().width) / 2.0f + NODE_GAP;
            }

            // ----------------------------------------------------
            // ДОБАВЛЕНИЕ ПОДДЕРЕВЬЕВ
            // ----------------------------------------------------

            auto appendSubtree = [&](const Layout& child, float dx) ->int {
                int base = static_cast<int>(result.nodes.size());

                for (auto node: child.nodes) {
                    node.x += dx;
                    node.y += LEVEL_HEIGHT;
                    result.nodes.push_back(node);
                }

                for (const auto& edge: child.edges) {
                    result.edges.emplace_back(edge.first + base, edge.second + base);
                }

                return base;
            };

            if (!left.nodes.empty()) {
                int leftRoot = appendSubtree(left, -offset);
                result.edges.emplace_back(0, leftRoot);
            }

            if (!right.nodes.empty()) {
                int rightRoot = appendSubtree(right, offset);
                result.edges.emplace_back(0, rightRoot);
            }

            // ----------------------------------------------------
            // КОНТУРЫ ТЕКУЩЕГО ДЕРЕВА
            // ----------------------------------------------------

            float halfWidth = visual.width / 2.0f;

            result.leftContour.push_back(-halfWidth);
            result.rightContour.push_back(halfWidth);

            size_t maxLevels = std::max(left.leftContour.size(), right.leftContour.size());

            for (size_t i = 0; i < maxLevels; ++i) {
                bool hasLeft = i < left.leftContour.size();
                bool hasRight = i < right.leftContour.size();

                float minX = 0.0f;
                float maxX = 0.0f;

                if (hasLeft && hasRight) {
                    minX = std::min(left.leftContour[i] - offset, right.leftContour[i] + offset);

                    maxX = std::max(left.rightContour[i] - offset, right.rightContour[i] + offset);
                } else if (hasLeft) {
                    minX = left.leftContour[i] - offset;
                    maxX = left.rightContour[i] - offset;
                } else if (hasRight) {
                    minX = right.leftContour[i] + offset;
                    maxX = right.rightContour[i] + offset;
                }

                result.leftContour.push_back(minX);
                result.rightContour.push_back(maxX);
            }

            return result;
        };

        Layout layout = build(root);

        nodes = std::move(layout.nodes);
        edges = std::move(layout.edges);

        // Центрируем дерево относительно его корня.
        if (!nodes.empty()) {
            float minX = nodes.front().x;
            float maxX = nodes.front().x;

            for (const auto& node: nodes) {
                minX = std::min(minX, node.x - node.width / 2.0f);
                maxX = std::max(maxX, node.x + node.width / 2.0f);
            }

            float center = (minX + maxX) / 2.0f;

            for (auto& node: nodes) {
                node.x -= center;
            }
        }
    }
} // namespace

// ============================================================
// ОБЩАЯ ОТРИСОВКА
// ============================================================

void TreeVisualizer::DrawNodes(
    const std::vector<VisualNode>& nodes, const std::vector<std::pair<int, int> >& edges, const char* id,
    ClickCallback callback) {
    if (nodes.empty()) {
        ImGui::TextDisabled("Tree is empty");
        return;
    }

    ViewState& state = viewStates[id];

    ImVec2 available = ImGui::GetContentRegionAvail();

    float canvasWidth = std::max(1.0f, available.x);
    float canvasHeight = std::max(100.0f, available.y);

    ImVec2 canvasSize(canvasWidth, canvasHeight);

    ImGui::InvisibleButton(id, canvasSize);

    ImVec2 canvasPos = ImGui::GetItemRectMin();
    bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();

    // --------------------------------------------------------
    // МАСШТАБИРОВАНИЕ
    // --------------------------------------------------------

    if (hovered) {
        float wheel = ImGui::GetIO().MouseWheel;

        if (wheel != 0.0f) {
            float oldZoom = state.zoom;

            state.zoom *= (wheel > 0.0f) ? 1.1f : 0.9f;
            state.zoom = std::clamp(state.zoom, MIN_ZOOM, MAX_ZOOM);

            ImVec2 mouse = ImGui::GetIO().MousePos;

            float ratio = state.zoom / oldZoom;

            float originX = canvasPos.x + canvasWidth * 0.5f;
            float originY = canvasPos.y + 60.0f;

            state.pan.x = mouse.x - originX - (mouse.x - originX - state.pan.x) * ratio;

            state.pan.y = mouse.y - originY - (mouse.y - originY - state.pan.y) * ratio;
        }

        if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
            ImVec2 delta = ImGui::GetIO().MouseDelta;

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
        if (edge.first < 0 || edge.second < 0 || edge.first >= static_cast<int>(nodes.size()) || edge.second >=
            static_cast<int>(nodes.size())) {
            continue;
        }

        const VisualNode& parent = nodes[edge.first];
        const VisualNode& child = nodes[edge.second];

        ImVec2 p1 = screenPosition(parent.x, parent.y);
        ImVec2 p2 = screenPosition(child.x, child.y);

        draw->AddLine(p1, p2, EDGE_COLOR, std::max(1.0f, 2.0f * state.zoom));
    }

    // --------------------------------------------------------
    // ГРАНИЦЫ УЗЛОВ B-TREE
    // --------------------------------------------------------

    struct GroupBounds {
        ImVec2 min = ImVec2(0.0f, 0.0f);
        ImVec2 max = ImVec2(0.0f, 0.0f);
        bool initialized = false;
    };

    std::unordered_map<int, GroupBounds> groupBounds;

    for (const VisualNode& node: nodes) {
        if (node.groupId < 0) {
            continue;
        }

        ImVec2 center = screenPosition(node.x, node.y);

        ImVec2 half(node.width * state.zoom * 0.5f, node.height * state.zoom * 0.5f);

        ImVec2 nodeMin(center.x - half.x, center.y - half.y);

        ImVec2 nodeMax(center.x + half.x, center.y + half.y);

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

    // --------------------------------------------------------
    // УЗЛЫ
    // --------------------------------------------------------

    int clickedValue = 0;
    bool clicked = false;

    ImVec2 mouse = ImGui::GetIO().MousePos;

    for (const VisualNode& node: nodes) {
        ImVec2 center = screenPosition(node.x, node.y);

        float width = node.width * state.zoom;
        float height = node.height * state.zoom;

        ImVec2 min(center.x - width * 0.5f, center.y - height * 0.5f);

        ImVec2 max(center.x + width * 0.5f, center.y + height * 0.5f);

        ImU32 color = NORMAL_COLOR;

        if (node.color == 1) {
            color = RED_COLOR;
        } else if (node.color == 2) {
            color = BLACK_COLOR;
        }

        if (node.circle) {
            float radius = std::min(width, height) * 0.5f;

            draw->AddCircleFilled(center, radius, color, 48);

            draw->AddCircle(center, radius, BORDER_COLOR, 48, std::max(1.0f, 1.5f * state.zoom));
        } else if (node.square) {
            draw->AddRectFilled(min, max, color);

            draw->AddRect(min, max, BORDER_COLOR, 0.0f, 0, std::max(1.0f, 1.5f * state.zoom));
        } else {
            draw->AddRectFilled(min, max, color, 8.0f * state.zoom);

            draw->AddRect(min, max, BORDER_COLOR, 8.0f * state.zoom, 0, std::max(1.0f, 1.5f * state.zoom));
        }

        // Текст.
        float fontSize = ImGui::GetFontSize() * state.zoom;
        ImVec2 textSize = ImGui::CalcTextSize(node.label.c_str());

        draw->AddText(ImGui::GetFont(), fontSize,
                      ImVec2(center.x - textSize.x * state.zoom * 0.5f, center.y - textSize.y * state.zoom * 0.5f),
                      TEXT_COLOR, node.label.c_str());

        // Удаление нажатием на узел.
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && mouse.x >= min.x && mouse.x <= max.x && mouse.y
            >= min.y && mouse.y <= max.y) {
            clicked = true;
            clickedValue = node.value;
        }
    }

    draw->PopClipRect();

    if (clicked && callback) {
        callback(clickedValue);
    }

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
        if (node == nullptr || visited.count(node)) {
            return 0.0f;
        }

        visited.insert(node);

        float ownWidth = 0.0f;

        for (int key: node->keys) {
            VisualNode visual;

            visual.value = key;
            visual.label = std::to_string(key);
            visual.square = true;

            CalculateSize(visual);

            ownWidth += std::max(48.0f, visual.width);
        }

        if (!node->keys.empty()) {
            ownWidth += static_cast<float>(node->keys.size() - 1) * KEY_GAP;
        }

        float childrenWidth = 0.0f;

        for (Node* child: node->children) {
            childrenWidth += measure(child);
        }

        if (node->children.size() > 1) {
            childrenWidth += static_cast<float>(node->children.size() - 1) * NODE_GAP;
        }

        float result = std::max(ownWidth, childrenWidth);

        subtreeWidths[node] = result;

        return result;
    };

    measure(tree.root);
    visited.clear();

    // --------------------------------------------------------
    // РАЗМЕЩЕНИЕ УЗЛОВ
    // --------------------------------------------------------

    int nextGroupId = 0;

    std::function<void(Node*, float, int)> place = [&](Node* node, float startX, int depth) {
        if (node == nullptr || visited.count(node)) {
            return;
        }

        visited.insert(node);

        float totalWidth = subtreeWidths[node];

        float ownWidth = 0.0f;
        std::vector<float> keyWidths;

        for (int key: node->keys) {
            VisualNode visual;

            visual.value = key;
            visual.label = std::to_string(key);
            visual.square = true;

            CalculateSize(visual);

            float side = std::max(48.0f, visual.width);

            keyWidths.push_back(side);
            ownWidth += side;
        }

        if (!node->keys.empty()) {
            ownWidth += static_cast<float>(node->keys.size() - 1) * KEY_GAP;
        }

        float childWidth = 0.0f;

        for (Node* child: node->children) {
            childWidth += subtreeWidths[child];
        }

        if (node->children.size() > 1) {
            childWidth += static_cast<float>(node->children.size() - 1) * NODE_GAP;
        }

        float childX = startX + (totalWidth - childWidth) * 0.5f;

        for (Node* child: node->children) {
            place(child, childX, depth + 1);
            childX += subtreeWidths[child] + NODE_GAP;
        }

        int groupId = nextGroupId++;

        float keyX = startX + (totalWidth - ownWidth) * 0.5f;

        std::vector<int> indices;

        for (std::size_t i = 0; i < node->keys.size(); ++i) {
            VisualNode visual;

            visual.value = node->keys[i];
            visual.label = std::to_string(node->keys[i]);
            visual.square = true;
            visual.groupId = groupId;

            CalculateSize(visual);

            float side = keyWidths[i];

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
            float first = nodes[indices.front()].x;
            float last = nodes[indices.back()].x;

            groupCenters[node] = (first + last) * 0.5f;
        }
    };

    if (tree.root != nullptr) {
        place(tree.root, 0.0f, 0);
    }

    // --------------------------------------------------------
    // СВЯЗИ
    // --------------------------------------------------------

    std::function<void(Node*)> makeEdges = [&](Node* node) {
        if (node == nullptr || !groupCenters.count(node)) {
            return;
        }

        for (Node* child: node->children) {
            if (child == nullptr || !groupCenters.count(child)) {
                continue;
            }

            const auto& parentIndices = groupIndices[node];
            const auto& childIndices = groupIndices[child];

            if (parentIndices.empty() || childIndices.empty()) {
                continue;
            }

            int parentIndex = parentIndices[parentIndices.size() / 2];

            int childIndex = childIndices[childIndices.size() / 2];

            edges.emplace_back(parentIndex, childIndex);

            makeEdges(child);
        }
    };

    makeEdges(tree.root);

    // --------------------------------------------------------
    // ЦЕНТРИРОВАНИЕ
    // --------------------------------------------------------

    if (!nodes.empty() && tree.root != nullptr) {
        float totalWidth = subtreeWidths[tree.root];

        for (auto& node: nodes) {
            node.x -= totalWidth * 0.5f;
        }
    }

    DrawNodes(nodes, edges, id, callback);
}
