#ifndef INTERFACE_H
#define INTERFACE_H

#include "avl.h"
#include "red_black.h"
#include "splay.h"
#include "treap.h"
#include "b.h"

#include <set>

class Interface {
private:
    avl avlTree;
    red_black rbTree;
    splay splayTree;
    dek treapTree;
    b bTree{2};

    std::set<int> values;

    int inputValue = 0;
    int randomCount = 10;
    int selectedTab = 0;

    void Insert(int value);
    void InsertRandom(int count);
    void Remove(int value);
    void Clear();

    void DrawControls();
    void DrawTabs();
    void DrawStatistics();

public:
    void Draw();
};

#endif // INTERFACE_H
