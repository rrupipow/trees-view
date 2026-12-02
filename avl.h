//
// Created by ruslana on 23.11.2026.
//

#ifndef ALL_TREES_UI_AVL_H
#define ALL_TREES_UI_AVL_H
#include <algorithm>

class avl {
private:
    struct Node {
        int val;
        Node* left;
        Node* right;
        int h;

        Node(int v) : val(v), left(nullptr), right(nullptr), h(1) {}
    };

    Node* find(Node* node, int val);

    Node* root = nullptr;

    int height(Node* node) {
        if (node == nullptr) return 0;
        return std::max(height(node->left), height(node->right)) + 1;
    }

    int bf(Node* node) { return height(node->left) - height(node->right); }

    void update(Node* node) { node->h = height(node); }

    Node* rotateleft(Node* node);

    Node* rotateright(Node* node);

    Node* balance(Node* node);

    Node* insert(Node* node, int val);

    Node* deletev(Node* node, int val);

    void clear(Node* node) {
        if (node == nullptr) {
            return;
        }
        clear(node->left);
        clear(node->right);
        delete node;
    }
    friend class TreeVisualizer;

public:
    avl() = default;

    ~avl() { clear(root); }

    void insert(int v) { root = insert(root, v); }

    void remove(int v) { root = deletev(root, v); }

    bool find(int value) { return find(root, value); }
};

#endif  // ALL_TREES_UI_AVL_H
