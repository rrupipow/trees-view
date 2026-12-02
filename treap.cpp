//
// Created by ruslana on 24.11.2026.
//

#include "treap.h"

void dek::split(Node* t, int p, Node*& l, Node*& r) {
    if (!t) {
        l = r = nullptr;
    } else if (t->val < p) {
        l = t;
        split(t->right, p, l->right, r);
    } else {
        r = t;
        split(t->left, p, l, r->left);
    }
}

dek::Node* dek::merge(Node* l, Node* r) {
    if (!l) return r;
    if (!r) return l;
    if (l->priority > r->priority) {
        l->right = merge(l->right, r);
        return l;
    }
    r->left = merge(l, r->left);
    return r;
}

dek::Node* dek::insert(Node* t, int val) {
    if (find(val)) return t;
    std::uniform_int_distribution<int> dist(0, 10000);
    Node* v = new Node(val, dist(gen));
    Node* l;
    Node* r;
    split(t, val, l, r);
    return merge(merge(l, v), r);
}

dek::Node* dek::deletev(Node* t, int val) {
    if (!t) return nullptr;
    if (t->val == val) {
        Node* res = merge(t->left, t->right);
        delete t;
        return res;
    }
    if (val < t->val) t->left = deletev(t->left, val);
    else t->right = deletev(t->right, val);
    return t;
}

bool dek::find(Node* t, int val) {
    while (t) {
        if (t->val == val) return true;
        if (val < t->val) t = t->left;
        else t = t->right;
    }
    return false;
}
