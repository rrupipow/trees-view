//
// Created by ruslana on 30.11.2026.
//

#include "b.h"
#include <algorithm>

b::b(int degree) : t(degree < 2 ? 2 : degree) {}

b::Node* b::find(Node* node, int val) {
    if (node == nullptr) return nullptr;

    int i = 0;

    while (i < static_cast<int>(node->keys.size()) && val > node->keys[i]) i++;

    if (i < static_cast<int>(node->keys.size()) && node->keys[i] == val) return node;

    if (node->leaf) return nullptr;

    return find(node->children[i], val);
}

void b::split(Node* node, int i) {
    Node* y = node->children[i];
    Node* z = new Node(y->leaf);

    int middle = y->keys[t - 1];

    z->keys.assign(y->keys.begin() + t, y->keys.end());

    y->keys.resize(t - 1);

    if (!y->leaf) {
        z->children.assign(y->children.begin() + t, y->children.end());

        y->children.resize(t);
    }

    node->children.insert(node->children.begin() + i + 1, z);
    node->keys.insert(node->keys.begin() + i, middle);
}

void b::insert(Node* node, int val) {
    int i = static_cast<int>(node->keys.size()) - 1;

    if (node->leaf) {
        node->keys.insert(std::lower_bound(node->keys.begin(), node->keys.end(), val), val);

        return;
    }

    while (i >= 0 && val < node->keys[i]) i--;

    i++;

    if (node->children[i]->keys.size() == 2 * t - 1) {
        split(node, i);

        if (val > node->keys[i]) i++;
    }

    insert(node->children[i], val);
}

int b::predecessor(Node* node) {
    while (!node->leaf) node = node->children.back();

    return node->keys.back();
}

int b::successor(Node* node) {
    while (!node->leaf) node = node->children.front();

    return node->keys.front();
}

void b::merge(Node* node, int i) {
    Node* left = node->children[i];
    Node* right = node->children[i + 1];

    left->keys.push_back(node->keys[i]);

    left->keys.insert(left->keys.end(), right->keys.begin(), right->keys.end());

    if (!left->leaf) {
        left->children.insert(left->children.end(), right->children.begin(), right->children.end());
    }

    node->keys.erase(node->keys.begin() + i);
    node->children.erase(node->children.begin() + i + 1);

    delete right;
}

void b::borrowleft(Node* node, int i) {
    Node* child = node->children[i];
    Node* sibling = node->children[i - 1];

    child->keys.insert(child->keys.begin(), node->keys[i - 1]);

    node->keys[i - 1] = sibling->keys.back();
    sibling->keys.pop_back();

    if (!child->leaf) {
        child->children.insert(child->children.begin(), sibling->children.back());

        sibling->children.pop_back();
    }
}

void b::borrowright(Node* node, int i) {
    Node* child = node->children[i];
    Node* sibling = node->children[i + 1];

    child->keys.push_back(node->keys[i]);

    node->keys[i] = sibling->keys.front();
    sibling->keys.erase(sibling->keys.begin());

    if (!child->leaf) {
        child->children.push_back(sibling->children.front());
        sibling->children.erase(sibling->children.begin());
    }
}

void b::deletev(Node* node, int val) {
    int i = 0;

    while (i < static_cast<int>(node->keys.size()) && node->keys[i] < val) i++;

    if (i < static_cast<int>(node->keys.size()) && node->keys[i] == val) {

        if (node->leaf) {
            node->keys.erase(node->keys.begin() + i);
        } else if (node->children[i]->keys.size() >= t) {
            int pred = predecessor(node->children[i]);

            node->keys[i] = pred;
            deletev(node->children[i], pred);
        } else if (node->children[i + 1]->keys.size() >= t) {
            int succ = successor(node->children[i + 1]);

            node->keys[i] = succ;
            deletev(node->children[i + 1], succ);
        } else {
            merge(node, i);
            deletev(node->children[i], val);
        }

        return;
    }

    if (node->leaf) return;

    bool last = (i == static_cast<int>(node->keys.size()));

    if (node->children[i]->keys.size() == t - 1) {
        if (i > 0 && node->children[i - 1]->keys.size() >= t) {
            borrowleft(node, i);
        } else if (i < static_cast<int>(node->keys.size()) && node->children[i + 1]->keys.size() >= t) {
            borrowright(node, i);
        } else {
            if (i < static_cast<int>(node->keys.size())) {
                merge(node, i);
            } else {
                merge(node, i - 1);
                i--;
            }
        }
    }

    if (last && i > static_cast<int>(node->keys.size())) i--;

    deletev(node->children[i], val);
}

void b::clear(Node* node) {
    if (node == nullptr) return;

    for (Node* child: node->children) clear(child);

    delete node;
}

b::~b() {
    clear(root);
}

void b::insert(int v) {
    if (find(v)) return;

    if (root == nullptr) {
        root = new Node(true);
        root->keys.push_back(v);
        return;
    }

    if (root->keys.size() == 2 * t - 1) {
        Node* newroot = new Node(false);

        newroot->children.push_back(root);
        root = newroot;

        split(root, 0);
    }

    insert(root, v);
}

void b::remove(int v) {
    if (!find(v)) return;

    deletev(root, v);

    if (root->keys.empty()) {
        Node* oldroot = root;

        if (root->leaf) root = nullptr;
        else root = root->children[0];

        delete oldroot;
    }
}

bool b::find(int value) {
    return find(root, value) != nullptr;
}
