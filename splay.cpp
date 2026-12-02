#include "splay.h"

splay::Node* splay::zig(Node* node) {
    Node* parent = node->parent;
    Node* grandparent = parent->parent;

    parent->left = node->right;

    if (node->right != nullptr) {
        node->right->parent = parent;
    }

    node->right = parent;
    parent->parent = node;

    node->parent = grandparent;

    if (grandparent != nullptr) {
        if (grandparent->left == parent) {
            grandparent->left = node;
        } else {
            grandparent->right = node;
        }
    }

    return node;
}

splay::Node* splay::zag(Node* node) {
    Node* parent = node->parent;
    Node* grandparent = parent->parent;

    parent->right = node->left;

    if (node->left != nullptr) {
        node->left->parent = parent;
    }

    node->left = parent;
    parent->parent = node;

    node->parent = grandparent;

    if (grandparent != nullptr) {
        if (grandparent->left == parent) {
            grandparent->left = node;
        } else {
            grandparent->right = node;
        }
    }

    return node;
}

splay::Node* splay::splayv(Node* node) {
    if (!node) return nullptr;

    while (node->parent) {
        Node* parent = node->parent;
        Node* grand = parent->parent;

        if (!grand) {
            if (node == parent->left) zig(node);
            else zag(node);
        } else if (node == parent->left && parent == grand->left) {
            zig(parent);
            zig(node);
        } else if (node == parent->right && parent == grand->right) {
            zag(parent);
            zag(node);
        } else if (node == parent->right && parent == grand->left) {
            zag(node);
            zig(node);
        } else {
            zig(node);
            zag(node);
        }
    }

    return node;
}

splay::Node* splay::insert(Node* node, int val) {
    if (node == nullptr) {
        return new Node(val);
    }

    Node* current = node;
    Node* parent = nullptr;

    while (current != nullptr) {
        parent = current;

        if (val < current->val) {
            current = current->left;
        } else if (val > current->val) {
            current = current->right;
        } else {
            return splayv(current);
        }
    }

    Node* newNode = new Node(val);
    newNode->parent = parent;

    if (val < parent->val) {
        parent->left = newNode;
    } else {
        parent->right = newNode;
    }

    return splayv(newNode);
}

splay::Node* splay::deletev(Node* node, int val) {
    if (node == nullptr) {
        return nullptr;
    }

    Node* current = node;

    while (current != nullptr && current->val != val) {
        if (val < current->val) {
            current = current->left;
        } else {
            current = current->right;
        }
    }

    if (current == nullptr) {
        return node;
    }

    node = splayv(current);

    Node* left = node->left;
    Node* right = node->right;

    if (left != nullptr) {
        left->parent = nullptr;
    }

    if (right != nullptr) {
        right->parent = nullptr;
    }

    delete node;

    if (left == nullptr) {
        return right;
    }

    Node* maxLeft = left;

    while (maxLeft->right != nullptr) {
        maxLeft = maxLeft->right;
    }

    left = splayv(maxLeft);

    left->right = right;

    if (right != nullptr) {
        right->parent = left;
    }

    return left;
}
