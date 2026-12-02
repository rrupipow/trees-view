#include "avl.h"


avl::Node* avl::find(Node* node, int val) {
    if (node == nullptr) {
        return nullptr;
    }

    if (val < node->val) {
        return find(node->left, val);
    }

    if (val > node->val) {
        return find(node->right, val);
    }

    return node;
}


avl::Node* avl::rotateleft(Node* node) {
    if (node == nullptr || node->right == nullptr) {
        return node;
    }

    Node* newRoot = node->right;

    node->right = newRoot->left;
    newRoot->left = node;

    update(node);
    update(newRoot);

    return newRoot;
}

avl::Node* avl::rotateright(Node* node) {
    if (node == nullptr || node->left == nullptr) {
        return node;
    }

    Node* newRoot = node->left;

    node->left = newRoot->right;
    newRoot->right = node;

    update(node);
    update(newRoot);

    return newRoot;
}


avl::Node* avl::balance(Node* node) {
    if (node == nullptr) {
        return nullptr;
    }

    update(node);

    int factor = bf(node);

    // LL или LR
    if (factor > 1) {
        // LR: сначала левое вращение ребёнка.
        if (bf(node->left) < 0) {
            node->left = rotateleft(node->left);
        }

        // LL: правое вращение текущего узла.
        return rotateright(node);
    }

    // RR или RL
    if (factor < -1) {
        // RL: сначала правое вращение ребёнка.
        if (bf(node->right) > 0) {
            node->right = rotateright(node->right);
        }

        // RR: левое вращение текущего узла.
        return rotateleft(node);
    }

    return node;
}


avl::Node* avl::insert(Node* node, int val) {
    if (node == nullptr) {
        return new Node(val);
    }

    if (val < node->val) {
        node->left = insert(node->left, val);
    } else if (val > node->val) {
        node->right = insert(node->right, val);
    } else {
        // Дубликаты не вставляем.
        return node;
    }

    return balance(node);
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
        // Нет левого ребёнка.
        if (node->left == nullptr) {
            Node* temp = node->right;
            delete node;
            return temp;
        }

        // Нет правого ребёнка.
        if (node->right == nullptr) {
            Node* temp = node->left;
            delete node;
            return temp;
        }

        // Два ребёнка: ищем минимальный элемент справа.
        Node* successor = node->right;

        while (successor->left != nullptr) {
            successor = successor->left;
        }

        node->val = successor->val;

        node->right = deletev(node->right, successor->val);
    }

    return balance(node);
}

void avl::clear(Node* node) {
    if (node == nullptr) {
        return;
    }

    clear(node->left);
    clear(node->right);

    delete node;
}
