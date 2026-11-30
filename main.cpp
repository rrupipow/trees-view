#include <iostream>

#include "avl.h"
#include "red_black.h"
#include "splay.h"
#include "treap.h"

int main() {
    avl tree;

    tree.insert(5);
    tree.insert(6);
    tree.insert(7);
    tree.remove(5);
    return 0;
}
