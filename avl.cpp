//
// Created by ruslana on 23.11.2026.
//

#include "avl.h"

avl::Node* avl::find(Node* node, int val) {
    if (node == nullptr) {
        return nullptr;
    }
    if (val < node->val) {
        return find(node->left, val);
    } else if (val > node->val) {
        return find(node->right, val);
    }
    return node;
}

avl::Node* avl::deletev(Node* node, int val) {
    if (node == nullptr) {
        return nullptr;
    }
    if (val < node->val) {
        node->left = deletev(node->left, val);
    } else if (val > node->val) {
        node->right = deletev(node->right, val);
    } else {
        if (node->left == nullptr) {
            Node* temp = node->right;
            delete node;
            return temp;
        } else if (node->right == nullptr) {
            Node* temp = node->left;
            delete node;
            return temp;
        } else {
            Node* minN = node->right;
            while (minN->left != nullptr) {
                minN = minN->left;
            }
            node->val = minN->val;
            node->right = deletev(node->right, minN->val);
        }
    }
    return balance(node);
}

avl::Node* avl::insert(Node* node, int val) {
    if (node == nullptr) {
        return new Node(val);
    }
    if (val < node->val) {
        node->left = insert(node->left, val);
    } else {
        node->right = insert(node->right, val);
    }
    return balance(node);
}

avl::Node* avl::rotateleft(Node* node) {
    if (node->right == nullptr) return nullptr;
    Node* temp = node->right;
    node->right = temp->left;
    temp->left = node;
    update(node);
    update(temp);
    return temp;
}

avl::Node* avl::rotateright(Node* node) {
    if (node->left == nullptr) return nullptr;
    Node* temp = node->left;
    node->left = temp->right;
    temp->right = node;
    update(node);
    update(temp);
    return temp;
}

avl::Node* avl::balance(Node* node) {
    if (node == nullptr) return nullptr;

    update(node);

    if (bf(node) == 2) {
        if (bf(node->left) < 0) {
            node->left = rotateleft(node->left);
        }
        return rotateright(node);
    }

    if (bf(node) == -2) {
        if (bf(node->right) > 0) {
            node->right = rotateright(node->right);
        }
        return rotateleft(node);
    }

    return node;
}
