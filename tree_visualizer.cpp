
#include "tree_visualizer.h"
#include "imgui.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <cmath>
#include <string>

namespace {

struct ViewState {
    float zoom = 1.0f;
    ImVec2 pan = ImVec2(0, 0);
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

void CalculateSize(TreeVisualizer::VisualNode& node) {
    ImVec2 textSize = ImGui::CalcTextSize(node.label.c_str());

    node.width = textSize.x + PADDING_X * 2;
    node.height = textSize.y + PADDING_Y * 2;

    if (node.square) {
        float side = std::max(node.width, node.height);
        node.width = side;
        node.height = side;
    }
}

// Общий обход для AVL, КЧД, Splay и декартова дерева.
// Доступ к полям передаётся через функции-getter.

template <
    typename Node,
    typename GetLeft,
    typename GetRight,
    typename GetValue,
    typename GetColor,
    typename GetPriority
>
void BuildBinaryLayout(
    Node* root,
    std::vector<TreeVisualizer::VisualNode>& nodes,
    std::vector<std::pair<int, int>>& edges,
    GetLeft getLeft,
    GetRight getRight,
    GetValue getValue,
    GetColor getColor,
    GetPriority getPriority,
    bool treap
) {
    std::unordered_set<Node*> visited;
    std::unordered_map<Node*, int> indices;

    float currentX = 0;

    std::function<void(Node*, int)> dfs =
        [&](Node* node, int depth) {
            if (!node || visited.count(node))
                return;

            visited.insert(node);

            dfs(getLeft(node), depth + 1);

            TreeVisualizer::VisualNode visual;

            visual.value = getValue(node);
            visual.color = getColor(node);

            if (treap) {
                visual.priority = getPriority(node);

                visual.label =
                    std::to_string(visual.value) +
                    "\np:" + std::to_string(visual.priority);

                visual.square = true;
            } else {
                visual.label = std::to_string(visual.value);
            }

            visual.y = depth * LEVEL_HEIGHT;

            CalculateSize(visual);

            visual.x = currentX + visual.width / 2;

            currentX += visual.width + NODE_GAP;

            int index = static_cast<int>(nodes.size());

            nodes.push_back(visual);
            indices[node] = index;

            dfs(getRight(node), depth + 1);
        };

    dfs(root, 0);

    std::function<void(Node*)> makeEdges =
        [&](Node* node) {
            if (!node || !visited.count(node))
                return;

            int parentIndex = indices[node];

            Node* left = getLeft(node);
            Node* right = getRight(node);

            if (left && indices.count(left)) {
                edges.emplace_back(parentIndex, indices[left]);
                makeEdges(left);
            }

            if (right && indices.count(right)) {
                edges.emplace_back(parentIndex, indices[right]);
                makeEdges(right);
            }
        };

    makeEdges(root);

    if (!nodes.empty()) {
        float totalWidth = currentX - NODE_GAP;

        for (auto& node : nodes)
            node.x -= totalWidth / 2;
    }
}

}

// ============================================================
// ОБЩАЯ ОТРИСОВКА
// ============================================================

void TreeVisualizer::DrawNodes(
    const std::vector<VisualNode>& nodes,
    const std::vector<std::pair<int, int>>& edges,
    const char* id,
    ClickCallback callback
) {
    if (nodes.empty()) {
        ImGui::TextDisabled("Tree is empty");
        return;
    }

    ViewState& state = viewStates[id];

    float minX = nodes.front().x - nodes.front().width / 2;
    float maxX = nodes.front().x + nodes.front().width / 2;
    float maxY = 0;

    for (const auto& node : nodes) {
        minX = std::min(minX, node.x - node.width / 2);
        maxX = std::max(maxX, node.x + node.width / 2);

        maxY = std::max(maxY, node.y + node.height / 2);
    }

    float canvasWidth = std::max(700.0f, maxX - minX + 200.0f);
    float canvasHeight = std::max(450.0f, maxY + 150.0f);

    ImVec2 canvasSize(canvasWidth, canvasHeight);

    ImGui::InvisibleButton(id, canvasSize);

    ImVec2 canvasPos = ImGui::GetItemRectMin();
    bool hovered = ImGui::IsItemHovered();

    ImDrawList* draw = ImGui::GetWindowDrawList();

    // Масштабирование относительно положения курсора.

    if (hovered) {
        float wheel = ImGui::GetIO().MouseWheel;

        if (wheel != 0.0f) {
            float oldZoom = state.zoom;

            state.zoom *= wheel > 0 ? 1.1f : 0.9f;
            state.zoom = std::clamp(state.zoom, MIN_ZOOM, MAX_ZOOM);

            ImVec2 mouse = ImGui::GetIO().MousePos;

            float ratio = state.zoom / oldZoom;

            float originX = canvasPos.x + canvasWidth / 2;
            float originY = canvasPos.y + 60.0f;

            state.pan.x =
                mouse.x - originX -
                (mouse.x - originX - state.pan.x) * ratio;

            state.pan.y =
                mouse.y - originY -
                (mouse.y - originY - state.pan.y) * ratio;
        }

        // Перемещение средней кнопкой мыши.

        if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
            ImVec2 delta = ImGui::GetIO().MouseDelta;

            state.pan.x += delta.x;
            state.pan.y += delta.y;
        }
    }

    auto screenPosition = [&](float x, float y) {
        return ImVec2(
            canvasPos.x + canvasWidth / 2 +
                state.pan.x + x * state.zoom,

            canvasPos.y + 60.0f +
                state.pan.y + y * state.zoom
        );
    };

    draw->PushClipRect(
        canvasPos,
        ImVec2(canvasPos.x + canvasWidth,
               canvasPos.y + canvasHeight),
        true
    );

    // Рёбра.

    for (const auto& edge : edges) {
        if (edge.first < 0 || edge.second < 0 ||
            edge.first >= static_cast<int>(nodes.size()) ||
            edge.second >= static_cast<int>(nodes.size()))
            continue;

        const auto& a = nodes[edge.first];
        const auto& b = nodes[edge.second];

        ImVec2 p1 = screenPosition(a.x, a.y);
        ImVec2 p2 = screenPosition(b.x, b.y);

        draw->AddLine(
            p1, p2, EDGE_COLOR,
            std::max(1.0f, 2.0f * state.zoom)
        );
    }

    // Узлы.

    int clickedValue = 0;
    bool clicked = false;

    ImVec2 mouse = ImGui::GetIO().MousePos;

    for (const auto& node : nodes) {
        ImVec2 center = screenPosition(node.x, node.y);

        float width = node.width * state.zoom;
        float height = node.height * state.zoom;

        ImVec2 min(
            center.x - width / 2,
            center.y - height / 2
        );

        ImVec2 max(
            center.x + width / 2,
            center.y + height / 2
        );

        ImU32 color = NORMAL_COLOR;

        if (node.color == 1)
            color = RED_COLOR;
        else if (node.color == 2)
            color = BLACK_COLOR;

        if (node.square) {
            draw->AddRectFilled(min, max, color);
            draw->AddRect(
                min, max,
                IM_COL32(210, 220, 235, 255),
                0.0f, 0, 1.5f * state.zoom
            );
        } else {
            draw->AddRectFilled(
                min, max, color, 9.0f * state.zoom
            );

            draw->AddRect(
                min, max,
                IM_COL32(190, 200, 215, 255),
                9.0f * state.zoom,
                0, 1.5f * state.zoom
            );
        }

        // Текст масштабируется вместе с узлом.

        draw->AddText(
            ImGui::GetFont(),
            ImGui::GetFontSize() * state.zoom,
            ImVec2(
                center.x -
                    ImGui::CalcTextSize(node.label.c_str()).x *
                    state.zoom / 2,

                center.y -
                    ImGui::CalcTextSize(node.label.c_str()).y *
                    state.zoom / 2
            ),
            TEXT_COLOR,
            node.label.c_str()
        );

        // Удаление нажатием на узел.

        if (hovered &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            mouse.x >= min.x && mouse.x <= max.x &&
            mouse.y >= min.y && mouse.y <= max.y) {

            clicked = true;
            clickedValue = node.value;
        }
    }

    draw->PopClipRect();

    if (clicked && callback)
        callback(clickedValue);

    ImGui::SetCursorScreenPos(
        ImVec2(canvasPos.x, canvasPos.y + canvasHeight + 5)
    );

    ImGui::TextDisabled(
        "Zoom: %.0f%% | Wheel: zoom | Middle mouse: move | Click node: delete",
        state.zoom * 100.0f
    );
}

// ============================================================
// AVL
// ============================================================

void TreeVisualizer::Draw(
    avl& tree,
    const char* id,
    ClickCallback callback
) {
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int>> edges;

    BuildBinaryLayout(
        tree.root, nodes, edges,
        [](auto* n) { return n->left; },
        [](auto* n) { return n->right; },
        [](auto* n) { return n->val; },
        [](auto*) { return 0; },
        [](auto*) { return -1; },
        false
    );

    DrawNodes(nodes, edges, id, callback);
}

// ============================================================
// RED-BLACK
// ============================================================

void TreeVisualizer::Draw(
    red_black& tree,
    const char* id,
    ClickCallback callback
) {
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int>> edges;

    BuildBinaryLayout(
        tree.root, nodes, edges,
        [](auto* n) { return n->left; },
        [](auto* n) { return n->right; },
        [](auto* n) { return n->val; },
        [](auto* n) {
            return n->color == red_black::red ? 1 : 2;
        },
        [](auto*) { return -1; },
        false
    );

    DrawNodes(nodes, edges, id, callback);
}

// ============================================================
// SPLAY
// ============================================================

void TreeVisualizer::Draw(
    splay& tree,
    const char* id,
    ClickCallback callback
) {
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int>> edges;

    BuildBinaryLayout(
        tree.root, nodes, edges,
        [](auto* n) { return n->left; },
        [](auto* n) { return n->right; },
        [](auto* n) { return n->val; },
        [](auto*) { return 0; },
        [](auto*) { return -1; },
        false
    );

    DrawNodes(nodes, edges, id, callback);
}

// ============================================================
// TREAP
// ============================================================

void TreeVisualizer::Draw(
    dek& tree,
    const char* id,
    ClickCallback callback
) {
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int>> edges;

    BuildBinaryLayout(
        tree.root, nodes, edges,
        [](auto* n) { return n->left; },
        [](auto* n) { return n->right; },
        [](auto* n) { return n->val; },
        [](auto*) { return 0; },
        [](auto* n) { return n->priority; },
        true
    );

    DrawNodes(nodes, edges, id, callback);
}

// ============================================================
// B-TREE
// ============================================================

void TreeVisualizer::Draw(
    b& tree,
    const char* id,
    ClickCallback callback
) {
    using Node = b::Node;

    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int>> edges;

    std::unordered_set<Node*> visited;
    std::unordered_map<Node*, float> subtreeWidths;
    std::unordered_map<Node*, float> groupCenters;
    std::unordered_map<Node*, std::vector<int>> groupIndices;

    constexpr float KEY_GAP = 2.0f;

    // Рассчитываем ширину каждого поддерева.

    std::function<float(Node*)> measure =
        [&](Node* node) -> float {
            if (!node || visited.count(node))
                return 0;

            visited.insert(node);

            float ownWidth = 0;

            for (int key : node->keys) {
                VisualNode visual;

                visual.value = key;
                visual.label = std::to_string(key);
                visual.square = true;

                CalculateSize(visual);

                float side = std::max(48.0f, visual.width);

                ownWidth += side;
            }

            if (!node->keys.empty())
                ownWidth += (node->keys.size() - 1) * KEY_GAP;

            float childrenWidth = 0;

            for (Node* child : node->children) {
                childrenWidth += measure(child);
            }

            if (node->children.size() > 1)
                childrenWidth +=
                    (node->children.size() - 1) * NODE_GAP;

            float result = std::max(ownWidth, childrenWidth);

            subtreeWidths[node] = result;

            return result;
        };

    measure(tree.root);

    visited.clear();

    // Размещаем узлы.

    std::function<void(Node*, float, int)> place =
        [&](Node* node, float startX, int depth) {
            if (!node || visited.count(node))
                return;

            visited.insert(node);

            float totalWidth = subtreeWidths[node];

            float ownWidth = 0;

            std::vector<float> keyWidths;

            for (int key : node->keys) {
                VisualNode visual;

                visual.value = key;
                visual.label = std::to_string(key);
                visual.square = true;

                CalculateSize(visual);

                float side = std::max(48.0f, visual.width);

                keyWidths.push_back(side);
                ownWidth += side;
            }

            if (!node->keys.empty())
                ownWidth += (node->keys.size() - 1) * KEY_GAP;

            float childWidth = 0;

            for (Node* child : node->children)
                childWidth += subtreeWidths[child];

            if (node->children.size() > 1)
                childWidth +=
                    (node->children.size() - 1) * NODE_GAP;

            float childX = startX + (totalWidth - childWidth) / 2;

            for (Node* child : node->children) {
                place(child, childX, depth + 1);

                childX += subtreeWidths[child] + NODE_GAP;
            }

            float keyX = startX + (totalWidth - ownWidth) / 2;

            std::vector<int> indices;

            for (size_t i = 0; i < node->keys.size(); ++i) {
                VisualNode visual;

                visual.value = node->keys[i];
                visual.label = std::to_string(node->keys[i]);
                visual.square = true;

                CalculateSize(visual);

                float side = keyWidths[i];

                visual.width = side;
                visual.height = side;

                visual.x = keyX + side / 2;
                visual.y = depth * LEVEL_HEIGHT;

                indices.push_back(static_cast<int>(nodes.size()));
                nodes.push_back(visual);

                keyX += side + KEY_GAP;
            }

            groupIndices[node] = indices;

            if (!indices.empty()) {
                float first = nodes[indices.front()].x;
                float last = nodes[indices.back()].x;

                groupCenters[node] = (first + last) / 2;
            }
        };

    if (tree.root)
        place(tree.root, 0, 0);

    // Связываем родительские узлы с дочерними.

    std::function<void(Node*)> makeEdges =
        [&](Node* node) {
            if (!node || !groupCenters.count(node))
                return;

            for (Node* child : node->children) {
                if (!child || !groupCenters.count(child))
                    continue;

                int parentIndex = groupIndices[node].empty()
                    ? -1
                    : groupIndices[node][
                        groupIndices[node].size() / 2
                    ];

                int childIndex = groupIndices[child].empty()
                    ? -1
                    : groupIndices[child][
                        groupIndices[child].size() / 2
                    ];

                if (parentIndex >= 0 && childIndex >= 0)
                    edges.emplace_back(parentIndex, childIndex);

                makeEdges(child);
            }
        };

    makeEdges(tree.root);

    if (!nodes.empty()) {
        float totalWidth = subtreeWidths[tree.root];

        for (auto& node : nodes)
            node.x -= totalWidth / 2;
    }

    DrawNodes(nodes, edges, id, callback);
}
