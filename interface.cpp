
#include "interface.h"
#include "tree_visualizer.h"

#include "imgui.h"

#include <iostream>
#include <cstdlib>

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
        int value = rand() % 100;

        inputValue = value;
        Insert(value);
    }

    ImGui::SameLine();

    if (ImGui::Button("Clear")) {
        Clear();
    }
}

void Interface::DrawStatistics() {
    ImGui::Separator();

    ImGui::Text(
        "Elements: %d",
        static_cast<int>(values.size())
    );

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

            ImGui::BeginChild(
                "AVLCanvas",
                ImVec2(0, 0),
                true,
                ImGuiWindowFlags_None
            );

            TreeVisualizer::Draw(
                avlTree,
                "AVLView",
                removeClicked
            );

            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Red-Black")) {
            selectedTab = 1;

            ImGui::Text("Red-Black Tree");
            ImGui::Text("Red and black node coloring");
            ImGui::Separator();

            ImGui::BeginChild(
                "RBCanvas",
                ImVec2(0, 0),
                true,
                ImGuiWindowFlags_None
            );

            TreeVisualizer::Draw(
                rbTree,
                "RBView",
                removeClicked
            );

            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Splay")) {
            selectedTab = 2;

            ImGui::Text("Splay Tree");
            ImGui::Separator();

            ImGui::BeginChild(
                "SplayCanvas",
                ImVec2(0, 0),
                true,
                ImGuiWindowFlags_None
            );

            TreeVisualizer::Draw(
                splayTree,
                "SplayView",
                removeClicked
            );

            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Treap")) {
            selectedTab = 3;

            ImGui::Text("Treap");
            ImGui::Text("Binary search tree with priorities");
            ImGui::Separator();

            ImGui::BeginChild(
                "TreapCanvas",
                ImVec2(0, 0),
                true,
                ImGuiWindowFlags_None
            );

            TreeVisualizer::Draw(
                treapTree,
                "TreapView",
                removeClicked
            );

            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("B-Tree")) {
            selectedTab = 4;

            ImGui::Text("B-Tree");
            ImGui::Text("Minimum degree: 2");
            ImGui::Separator();

            ImGui::BeginChild(
                "BTreeCanvas",
                ImVec2(0, 0),
                true,
                ImGuiWindowFlags_None
            );

            TreeVisualizer::Draw(
                bTree,
                "BTreeView",
                removeClicked
            );

            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
}

void Interface::Draw() {
    ImGui::SetNextWindowSize(
        ImVec2(1200, 800),
        ImGuiCond_FirstUseEver
    );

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
