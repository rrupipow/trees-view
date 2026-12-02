//
// Created by ruslana on 24.11.2026.
//

#ifndef ALL_TREES_UI_SPLAY_H
#define ALL_TREES_UI_SPLAY_H

class splay {
private:
    struct Node {
        Node *left, *right, *parent;
        int val;

        Node(int v) : val(v), left(nullptr), right(nullptr), parent(nullptr) {}
    };

    Node* root = nullptr;

    Node* splayv(Node* node);

    Node* zig(Node* node);

    Node* zag(Node* node);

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
    splay() = default;

    ~splay() { clear(root); }

    void insert(int v) { root = insert(root, v); }

    void remove(int v) { root = deletev(root, v); }
};

#endif  // ALL_TREES_UI_SPLAY_H
