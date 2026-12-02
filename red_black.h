//
// Created by ruslana on 24.11.2026.
//


#ifndef ALL_TREES_UI_RED_BLACK_H
#define ALL_TREES_UI_RED_BLACK_H

class red_black {
private:
    enum Color { red, black };

    struct Node {
        int val;
        Color color;
        Node* left;
        Node* right;
        Node* parent;

        Node(int v) : val(v), color(red), left(nullptr), right(nullptr), parent(nullptr) {}
    };

    Node* root = nullptr;

    Node* find(Node* node, int val);

    void rotateleft(Node* node);

    void rotateright(Node* node);

    void fixinsert(Node* node);

    void fixdelete(Node* node, Node* parent);

    Node* minimum(Node* node);

    void transplant(Node* u, Node* v);

    void deletev(Node* node, int val);

    void clear(Node* node);
    friend class TreeVisualizer;
public:
    red_black() = default;

    ~red_black();

    void insert(int v);

    void remove(int v);

    bool find(int value);
};

#endif // ALL_TREES_UI_RED_BLACK_H
