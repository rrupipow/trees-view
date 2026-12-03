#include "interface.h"
#include "tree_visualizer.h"

#include "imgui.h"

#include <algorithm>
#include <iostream>
#include <random>

namespace {
    // Отдельный генератор вместо rand(): равномерное распределение
    // по всему диапазону допустимых значений.
    std::mt19937& RandomEngine() {
        static std::mt19937 engine(std::random_device{}());
        return engine;
    }
}

void Interface::Insert(int value) {
    if (!values.insert(value).second) {
        return;
    }

    avlTree.insert(value);
    rbTree.insert(value);
    splayTree.insert(value);
    treapTree.insert(value);
    bTree.insert(value);
}

void Interface::InsertRandom(int count) {
    // Значения дерева ограничены диапазоном [0, 100000].
    constexpr int MIN_VALUE = 0;
    constexpr int MAX_VALUE = 100000;
    constexpr int VALUE_COUNT = MAX_VALUE - MIN_VALUE + 1;

    count = std::max(0, count);
    const int available = VALUE_COUNT - static_cast<int>(values.size());
    count = std::min(count, available);

    if (count == 0) {
        return;
    }

    std::uniform_int_distribution<int> distribution(MIN_VALUE, MAX_VALUE);
    int inserted = 0;

    while (inserted < count) {
        const int value = distribution(RandomEngine());

        // Insert возвращает void, поэтому размер множества используем
        // для определения, добавился ли новый уникальный элемент.
        const std::size_t oldSize = values.size();
        Insert(value);
        if (values.size() != oldSize) {
            ++inserted;
        }
    }

    if (!values.empty()) {
        inputValue = *values.rbegin();
    }
}

void Interface::Remove(int value) {
    if (values.erase(value) == 0) {
        return;
    }

    avlTree.remove(value);
    rbTree.remove(value);
    splayTree.remove(value);
    treapTree.deletev(value);
    bTree.remove(value);
}

void Interface::Clear() {
    while (!values.empty()) {
        Remove(*values.begin());
    }
}

void Interface::DrawControls() {
    ImGui::Text("TREE OPERATIONS");
    ImGui::Separator();

    ImGui::SetNextItemWidth(180);
    ImGui::InputInt("Value", &inputValue);

    ImGui::SameLine();
    if (ImGui::Button("Insert", ImVec2(100, 0))) {
        Insert(inputValue);
    }

    ImGui::SameLine();
    if (ImGui::Button("Random", ImVec2(100, 0))) {
        std::uniform_int_distribution<int> distribution(0, 100000);
        inputValue = distribution(RandomEngine());
        Insert(inputValue);
    }

    ImGui::Spacing();
    ImGui::SetNextItemWidth(100);
    ImGui::InputInt("N", &randomCount);
    randomCount = std::max(0, randomCount);

    ImGui::SameLine();
    if (ImGui::Button("Insert N random elements")) {
        InsertRandom(randomCount);
    }

    ImGui::SameLine();
    if (ImGui::Button("Clear")) {
        Clear();
    }
}

void Interface::DrawStatistics() {
    ImGui::Separator();

    ImGui::Text("Elements: %d", static_cast<int>(values.size()));

    ImGui::SameLine();
    ImGui::Text("| Synchronization: ON");
}

void Interface::DrawTabs() {
    auto removeClicked = [this](int value) {
        Remove(value);
    };

    if (ImGui::BeginTabBar("TreeTabs")) {
        if (ImGui::BeginTabItem("AVL")) {
            selectedTab = 0;
            ImGui::Text("AVL Tree");
            ImGui::Text("Self-balancing binary search tree");
            ImGui::Separator();
            ImGui::BeginChild("AVLCanvas", ImVec2(0, 0), true, ImGuiWindowFlags_None);
            TreeVisualizer::Draw(avlTree, "AVLView", removeClicked);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Red-Black")) {
            selectedTab = 1;
            ImGui::Text("Red-Black Tree");
            ImGui::Text("Red and black node coloring");
            ImGui::Separator();
            ImGui::BeginChild("RBCanvas", ImVec2(0, 0), true, ImGuiWindowFlags_None);
            TreeVisualizer::Draw(rbTree, "RBView", removeClicked);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Splay")) {
            selectedTab = 2;
            ImGui::Text("Splay Tree");
            ImGui::Separator();
            ImGui::BeginChild("SplayCanvas", ImVec2(0, 0), true, ImGuiWindowFlags_None);
            TreeVisualizer::Draw(splayTree, "SplayView", removeClicked);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Treap")) {
            selectedTab = 3;
            ImGui::Text("Treap");
            ImGui::Text("Binary search tree with priorities");
            ImGui::Separator();
            ImGui::BeginChild("TreapCanvas", ImVec2(0, 0), true, ImGuiWindowFlags_None);
            TreeVisualizer::Draw(treapTree, "TreapView", removeClicked);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("B-Tree")) {
            selectedTab = 4;
            ImGui::Text("B-Tree");
            ImGui::Text("Minimum degree: 2");
            ImGui::Separator();
            ImGui::BeginChild("BTreeCanvas", ImVec2(0, 0), true, ImGuiWindowFlags_None);
            TreeVisualizer::Draw(bTree, "BTreeView", removeClicked);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
}

void Interface::Draw() {
    ImGui::SetNextWindowSize(ImVec2(1200, 800), ImGuiCond_FirstUseEver);
    ImGui::Begin("Trees View");

    ImGui::Text("TREES VIEW");
    ImGui::SameLine();
    ImGui::TextDisabled("Interactive tree visualizer");

    DrawControls();
    DrawStatistics();
    ImGui::Spacing();
    DrawTabs();

    ImGui::End();
}
