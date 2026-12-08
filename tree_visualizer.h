#ifndef TREE_VISUALIZER_H
#define TREE_VISUALIZER_H

#include "avl.h"
#include "red_black.h"
#include "splay.h"
#include "treap.h"
#include "b.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

class TreeVisualizer {
public:
    struct VisualNode {
        float x = 0.0f;
        float y = 0.0f;
        float width = 0.0f;
        float height = 0.0f;

        int value = 0;
        int color = 0;
        int priority = -1;

        std::string label;

        // square: Treap и отдельные ключи B-tree.
        // circle: AVL, Red-Black и Splay.
        bool square = false;
        bool circle = false;

        // Одинаковый groupId объединяет ключи одного узла B-tree.
        int groupId = -1;
    };

    using ClickCallback = std::function<void(int)>;

    static void Draw(avl& tree, const char* id, ClickCallback callback);

    static void Draw(red_black& tree, const char* id, ClickCallback callback);

    static void Draw(splay& tree, const char* id, ClickCallback callback);

    static void Draw(dek& tree, const char* id, ClickCallback callback);

    static void Draw(b& tree, const char* id, ClickCallback callback);

    // Включает/выключает общий поиск сразу для всех деревьев.
    static void SetFindTarget(const char* id, bool enabled, int value = 0);

private:
    // Раскладка B-дерева.
    // Это метод класса, поэтому он имеет доступ к закрытым полям b.
    static void BuildBTreeLayout(
        b& tree,
        std::vector<VisualNode>& nodes,
        std::vector<std::pair<int, int>>& edges
    );

    static void DrawNodes(
        const std::vector<VisualNode>& nodes,
        const std::vector<std::pair<int, int>>& edges,
        const char* id,
        ClickCallback callback
    );
};

#endif // TREE_VISUALIZER_H