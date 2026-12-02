//
// Created by ruslana on 24.11.2026.
//

#ifndef ALL_TREES_UI_TREAP_H
#define ALL_TREES_UI_TREAP_H

#include <iostream>
#include <random>
#include <string>

class dek {
private:
    struct Node {
        int val;
        Node *left, *right;
        int priority;

        Node(int val, int pr) {
            val = val;
            left = right = nullptr;
            priority = pr;
        }
    };

    Node* root = nullptr;
    std::mt19937 gen{42};

    void split(Node* t, int p, Node*& l, Node*& r);

    Node* merge(Node* l, Node* r);

    Node* insert(Node* t, int val);

    Node* deletev(Node* t, int val);

    bool find(Node* t, int val);
    friend class TreeVisualizer;

public:
    void insert(int val) { root = insert(root, val); }

    void deletev(int val) { root = deletev(root, val); }

    bool find(int val) { return find(root, val); }
};

#endif  // ALL_TREES_UI_TREAP_H
