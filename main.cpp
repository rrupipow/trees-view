#include "interface.h"

#include "external/imgui/imgui.h"
#include "external/imgui/backends/imgui_impl_glfw.h"
#include "external/imgui/backends/imgui_impl_opengl3.h"

#include <GLFW/glfw3.h>
#include <cstdlib>

int main() {
    if (!glfwInit()) return -1;

    const char* glslVersion = "#version 130";

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow* window = glfwCreateWindow(1400, 900, "Trees View", nullptr, nullptr);

    if (window == nullptr) {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();

    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();

    ImGuiStyle& style = ImGui::GetStyle();

    // Зелёный акцент интерфейса.
    const ImVec4 green = ImVec4(0.15f, 0.75f, 0.38f, 1.00f);
    const ImVec4 greenHover = ImVec4(0.20f, 0.85f, 0.45f, 1.00f);
    const ImVec4 greenActive = ImVec4(0.10f, 0.60f, 0.30f, 1.00f);
    const ImVec4 greenDark = ImVec4(0.10f, 0.28f, 0.18f, 1.00f);

    style.Colors[ImGuiCol_CheckMark] = green;
    style.Colors[ImGuiCol_SliderGrab] = green;
    style.Colors[ImGuiCol_SliderGrabActive] = greenActive;

    style.Colors[ImGuiCol_Button] = greenDark;
    style.Colors[ImGuiCol_ButtonHovered] = green;
    style.Colors[ImGuiCol_ButtonActive] = greenActive;

    style.Colors[ImGuiCol_Header] = greenDark;
    style.Colors[ImGuiCol_HeaderHovered] = greenHover;
    style.Colors[ImGuiCol_HeaderActive] = greenActive;

    style.Colors[ImGuiCol_Tab] = greenDark;
    style.Colors[ImGuiCol_TabHovered] = greenHover;

    style.WindowRounding = 10.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 6.0f;
    style.TabRounding = 6.0f;

    style.WindowPadding = ImVec2(16, 16);
    style.FramePadding = ImVec2(10, 7);
    style.ItemSpacing = ImVec2(10, 10);

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glslVersion);

    Interface interface;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        interface.Draw();

        ImGui::Render();

        int displayWidth, displayHeight;

        glfwGetFramebufferSize(window, &displayWidth, &displayHeight);

        glViewport(0, 0, displayWidth, displayHeight);
        glClearColor(0.055f, 0.065f, 0.085f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();

    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
