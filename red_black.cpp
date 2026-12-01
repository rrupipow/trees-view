//
// Created by ruslana on 24.11.2026.
//

#include "red_black.h"

red_black::Node* red_black::find(Node* node, int val) {
    if (node == nullptr || node->val == val) return node;

    if (val < node->val) return find(node->left, val);

    return find(node->right, val);
}

void red_black::rotateleft(Node* node) {
    Node* temp = node->right;

    node->right = temp->left;

    if (temp->left != nullptr) temp->left->parent = node;

    temp->parent = node->parent;

    if (node->parent == nullptr) root = temp;
    else if (node == node->parent->left) node->parent->left = temp;
    else node->parent->right = temp;

    temp->left = node;
    node->parent = temp;
}

void red_black::rotateright(Node* node) {
    Node* temp = node->left;

    node->left = temp->right;

    if (temp->right != nullptr) temp->right->parent = node;

    temp->parent = node->parent;

    if (node->parent == nullptr) root = temp;
    else if (node == node->parent->right) node->parent->right = temp;
    else node->parent->left = temp;

    temp->right = node;
    node->parent = temp;
}

void red_black::fixinsert(Node* node) {
    while (node->parent != nullptr && node->parent->color == red) {

        Node* parent = node->parent;
        Node* grandparent = parent->parent;

        if (parent == grandparent->left) {
            Node* uncle = grandparent->right;

            if (uncle != nullptr && uncle->color == red) {
                parent->color = black;
                uncle->color = black;
                grandparent->color = red;
                node = grandparent;
            } else {
                if (node == parent->right) {
                    node = parent;
                    rotateleft(node);
                    parent = node->parent;
                    grandparent = parent->parent;
                }

                parent->color = black;
                grandparent->color = red;
                rotateright(grandparent);
            }
        } else {
            Node* uncle = grandparent->left;

            if (uncle != nullptr && uncle->color == red) {
                parent->color = black;
                uncle->color = black;
                grandparent->color = red;
                node = grandparent;
            } else {
                if (node == parent->left) {
                    node = parent;
                    rotateright(node);
                    parent = node->parent;
                    grandparent = parent->parent;
                }

                parent->color = black;
                grandparent->color = red;
                rotateleft(grandparent);
            }
        }
    }

    root->color = black;
}

red_black::Node* red_black::minimum(Node* node) {
    while (node->left != nullptr) node = node->left;

    return node;
}

void red_black::transplant(Node* u, Node* v) {
    if (u->parent == nullptr) root = v;
    else if (u == u->parent->left) u->parent->left = v;
    else u->parent->right = v;

    if (v != nullptr) v->parent = u->parent;
}

void red_black::fixdelete(Node* node, Node* parent) {
    while (node != root && (node == nullptr || node->color == black)) {

        if (parent == nullptr) break;

        if (node == parent->left) {
            Node* sibling = parent->right;

            if (sibling != nullptr && sibling->color == red) {
                sibling->color = black;
                parent->color = red;
                rotateleft(parent);
                sibling = parent->right;
            }

            if (sibling == nullptr) {
                node = parent;
                parent = node->parent;
                continue;
            }

            if ((sibling->left == nullptr || sibling->left->color == black) && (
                    sibling->right == nullptr || sibling->right->color == black)) {

                sibling->color = red;
                node = parent;
                parent = node->parent;
            } else {
                if (sibling->right == nullptr || sibling->right->color == black) {

                    if (sibling->left != nullptr) sibling->left->color = black;

                    sibling->color = red;
                    rotateright(sibling);
                    sibling = parent->right;
                }

                sibling->color = parent->color;
                parent->color = black;

                if (sibling->right != nullptr) sibling->right->color = black;

                rotateleft(parent);
                node = root;
                parent = nullptr;
            }
        } else {
            Node* sibling = parent->left;

            if (sibling != nullptr && sibling->color == red) {
                sibling->color = black;
                parent->color = red;
                rotateright(parent);
                sibling = parent->left;
            }

            if (sibling == nullptr) {
                node = parent;
                parent = node->parent;
                continue;
            }

            if ((sibling->left == nullptr || sibling->left->color == black) && (
                    sibling->right == nullptr || sibling->right->color == black)) {

                sibling->color = red;
                node = parent;
                parent = node->parent;
            } else {
                if (sibling->left == nullptr || sibling->left->color == black) {

                    if (sibling->right != nullptr) sibling->right->color = black;

                    sibling->color = red;
                    rotateleft(sibling);
                    sibling = parent->left;
                }

                sibling->color = parent->color;
                parent->color = black;

                if (sibling->left != nullptr) sibling->left->color = black;

                rotateright(parent);
                node = root;
                parent = nullptr;
            }
        }
    }

    if (node != nullptr) node->color = black;
}

void red_black::deletev(Node* node, int val) {
    Node* z = find(root, val);

    if (z == nullptr) return;

    Node* y = z;
    Color original = y->color;

    Node* x = nullptr;
    Node* parent = nullptr;

    if (z->left == nullptr) {
        x = z->right;
        parent = z->parent;
        transplant(z, z->right);

        if (x != nullptr) parent = x->parent;
    } else if (z->right == nullptr) {
        x = z->left;
        parent = z->parent;
        transplant(z, z->left);

        if (x != nullptr) parent = x->parent;
    } else {
        y = minimum(z->right);
        original = y->color;
        x = y->right;

        if (y->parent == z) {
            parent = y;

            if (x != nullptr) x->parent = y;
        } else {
            parent = y->parent;
            transplant(y, y->right);

            y->right = z->right;
            y->right->parent = y;
        }

        transplant(z, y);
        y->left = z->left;
        y->left->parent = y;
        y->color = z->color;

        if (x != nullptr) parent = x->parent;
    }

    delete z;

    if (original == black) fixdelete(x, parent);
}

void red_black::clear(Node* node) {
    if (node == nullptr) return;

    clear(node->left);
    clear(node->right);
    delete node;
}

red_black::~red_black() {
    clear(root);
}

void red_black::insert(int v) {
    if (find(v)) return;

    Node* node = new Node(v);
    Node* parent = nullptr;
    Node* cur = root;

    while (cur != nullptr) {
        parent = cur;

        if (v < cur->val) cur = cur->left;
        else cur = cur->right;
    }

    node->parent = parent;

    if (parent == nullptr) root = node;
    else if (v < parent->val) parent->left = node;
    else parent->right = node;

    fixinsert(node);
}

void red_black::remove(int v) {
    deletev(root, v);
}

bool red_black::find(int value) {
    return find(root, value) != nullptr;
}
