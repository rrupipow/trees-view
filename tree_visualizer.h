
#ifndef TREE_VISUALIZER_H
#define TREE_VISUALIZER_H

#include "avl.h"
#include "red_black.h"
#include "splay.h"
#include "treap.h"
#include "b.h"

#include <vector>
#include <string>
#include <functional>
#include <utility>

class TreeVisualizer {
public:
    struct VisualNode {
        float x = 0;
        float y = 0;
        float width = 0;
        float height = 0;

        int value = 0;
        int color = 0;
        int priority = -1;

        std::string label;
        bool square = false;
    };

    using ClickCallback = std::function<void(int)>;

    static void Draw(avl& tree, const char* id, ClickCallback callback);
    static void Draw(red_black& tree, const char* id, ClickCallback callback);
    static void Draw(splay& tree, const char* id, ClickCallback callback);
    static void Draw(dek& tree, const char* id, ClickCallback callback);
    static void Draw(b& tree, const char* id, ClickCallback callback);

private:
    static void DrawNodes(
        const std::vector<VisualNode>& nodes,
        const std::vector<std::pair<int, int>>& edges,
        const char* id,
        ClickCallback callback
    );
};

#endif
