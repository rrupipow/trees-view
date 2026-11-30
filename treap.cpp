//
// Created by ruslana on 24.11.2026.
//

#include "treap.h"

void dek::split(Node* t, int p, Node*& l, Node*& r) {
    if (!t) {
        l = r = nullptr;
    } else if (t->value < p) {
        l = t;
        split(t->r, p, l->r, r);
    } else {
        r = t;
        split(t->l, p, l, r->l);
    }
}

dek::Node* dek::merge(Node* l, Node* r) {
    if (!l) return r;
    if (!r) return l;
    if (l->priority > r->priority) {
        l->r = merge(l->r, r);
        return l;
    }
    r->l = merge(l, r->l);
    return r;
}

dek::Node* dek::insert(Node* t, int val) {
    if (find(val)) return t;
    Node* v = new Node(val, gen());
    Node* l;
    Node* r;
    split(t, val, l, r);
    return merge(merge(l, v), r);
}

dek::Node* dek::deletev(Node* t, int val) {
    if (!t) return nullptr;
    if (t->value == val) {
        Node* res = merge(t->l, t->r);
        delete t;
        return res;
    }
    if (val < t->value) t->l = deletev(t->l, val);
    else t->r = deletev(t->r, val);
    return t;
}

bool dek::find(Node* t, int val) {
    while (t) {
        if (t->value == val) return true;
        if (val < t->value) t = t->l;
        else t = t->r;
    }
    return false;
}
