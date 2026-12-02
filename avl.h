#ifndef ALL_TREES_UI_AVL_H
#define ALL_TREES_UI_AVL_H

#include <algorithm>
#include <iostream>

class TreeVisualizer;

class avl {
private:
    struct Node {
        int val;
        Node* left;
        Node* right;
        int h;

        explicit Node(int v)
            : val(v), left(nullptr), right(nullptr), h(1) {}
    };

    Node* root = nullptr;

    int height(Node* node) {
        return node == nullptr ? 0 : node->h;
    }

    int bf(Node* node) {
        if (node == nullptr) return 0;
        return height(node->left) - height(node->right);
    }

    void update(Node* node) {
        if (node != nullptr) {
            node->h = 1 + std::max(height(node->left), height(node->right));
        }
    }

    Node* rotateleft(Node* node);

    Node* rotateright(Node* node);

    Node* balance(Node* node);

    Node* insert(Node* node, int val);

    Node* deletev(Node* node, int val);

    Node* find(Node* node, int val);

    void clear(Node* node);

    friend class TreeVisualizer;

public:
    avl() = default;

    ~avl() {
        clear(root);
    }

    avl(const avl&) = delete;

    avl& operator=(const avl&) = delete;

    void insert(int value) {
        root = insert(root, value);
    }

    void remove(int value) {
        root = deletev(root, value);
    }

    bool find(int value) {
        return find(root, value) != nullptr;
    }

    int getHeight() {
        return height(root);
    }
};

#endif
