//
// Created by ruslana on 24.11.2026.
//

#include "splay.h"

splay::Node* splay::splayv(Node* node) {
  if (node->parent == nullptr) {
    return node;
  }
  if (node->parent->parent == nullptr) {
    if (node == node->parent->left) {
      return zig(node);
    }
    return zag(node);
  }
  if (node->parent == node->parent->parent->right) {
    if (node == node->parent->left) {
      return zig(zag(node->parent));
    }
    return zag(zag(node->parent));
  }
  if (node == node->parent->left) {
    return zig(zig(node->parent));
  }
  return zag(zig(node->parent));
}

splay::Node* splay::zig(Node* node) {
  if (node->left == nullptr) {
    return nullptr;
  }
  Node* temp = node->left;
  node->left = temp->right;
  if (temp->right != nullptr) {
    temp->right->parent = node;
  }
  temp->right = node;
  node->parent = temp;
  return temp;
}

splay::Node* splay::zag(Node* node) {
  if (node->right == nullptr) {
    return nullptr;
  }
  Node* temp = node->right;
  node->right = temp->left;
  if (temp->left != nullptr) {
    temp->left->parent = node;
  }
  temp->left = node;
  node->parent = temp;
  return temp;
}

splay::Node* splay::deletev(Node* node, int val) {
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
      if (temp != nullptr) {
        temp->parent = node->parent;
      }
      delete node;
      return temp;
    }
    if (node->right == nullptr) {
      Node* temp = node->left;
      if (temp != nullptr) {
        temp->parent = node->parent;
      }
      delete node;
      return temp;
    }
    Node* min_n = node->right;
    while (min_n->left != nullptr) {
      min_n = min_n->left;
    }
    node->val = min_n->val;
    node->right = deletev(node->right, min_n->val);
  }
  return splayv(node);
}

splay::Node* splay::insert(Node* node, int val) {
  if (node == nullptr) {
    return new Node(val);
  }
  if (val < node->val) {
    node->left = insert(node->left, val);
  } else {
    node->right = insert(node->right, val);
  }
  return splayv(node);
}