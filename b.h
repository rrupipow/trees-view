//
// Created by ruslana on 30.11.2026.
//

#ifndef ALL_TREES_UI_B_H
#define ALL_TREES_UI_B_H

#include <vector>

class b {
private:
    struct Node {
        std::vector<int> keys;
        std::vector<Node*> children;
        bool leaf;

        Node(bool is_leaf) : leaf(is_leaf) {}
    };

    Node* root = nullptr;
    int t;

    Node* find(Node* node, int val);

    void insert(Node* node, int val);

    void split(Node* node, int i);

    void deletev(Node* node, int val);

    void merge(Node* node, int i);

    void borrowleft(Node* node, int i);

    void borrowright(Node* node, int i);

    int predecessor(Node* node);

    int successor(Node* node);

    void clear(Node* node);
    friend class TreeVisualizer;

public:
    explicit b(int degree = 2);

    ~b();

    void insert(int v);

    void remove(int v);

    bool find(int value);
};


#endif //ALL_TREES_UI_B_H
