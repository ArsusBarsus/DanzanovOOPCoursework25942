#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <d3d11.h>
#include <tchar.h>
#include <cstdio>
#include "Task.h"
#include "Project.h"
#include "Assignee.h"

// Data
static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static bool                     g_SwapChainOccluded = false;
static UINT                     g_ResizeWidth = 0, g_ResizeHeight = 0;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

// Forward declarations of helper functions
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static ImVec4 getPriorityColor(Priority priority, bool completed)
{
    ImVec4 color;
    switch (priority)
    {
    case Priority::High:
        color = ImVec4(1.00f, 0.35f, 0.35f, 1.00f);
        break;
    case Priority::Medium:
        color = ImVec4(1.00f, 0.80f, 0.25f, 1.00f);
        break;
    case Priority::Low:
    default:
        color = ImVec4(0.40f, 0.85f, 0.55f, 1.00f);
        break;
    }

    if (completed)
    {
        color.x *= 0.55f;
        color.y *= 0.55f;
        color.z *= 0.55f;
        color.w = 0.75f;
    }
    return color;
}

static void unassignDeletedPerson(ProjectManager& projectManager, int deletedAssigneeId)
{
    const auto& projects = projectManager.getProjects();
    for (const auto& projPtr : projects)
    {
        if (!projPtr)
            continue;
        auto& tasks = projPtr->getTasks();
        for (auto& taskPtr : tasks)
        {
            if (taskPtr && taskPtr->getAssigneeId() == deletedAssigneeId)
            {
                taskPtr->setAssigneeId(AssigneeManager::kUnassignedId);
            }
        }
    }
}

// Main code
int main(int, char**)
{
    ImGui_ImplWin32_EnableDpiAwareness();
    float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"ImGui Example", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"Project Task Manager", WS_OVERLAPPEDWINDOW, 100, 100, (int)(1280 * main_scale), (int)(800 * main_scale), nullptr, nullptr, wc.hInstance, nullptr);

    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    // Загрузка шрифта с поддержкой кириллицы
    const char* fontPaths[] = {
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\arial.ttf"
    };
    bool fontLoaded = false;
    for (const char* path : fontPaths)
    {
        if (io.Fonts->AddFontFromFileTTF(path, 18.0f, nullptr, io.Fonts->GetGlyphRangesCyrillic()))
        {
            fontLoaded = true;
            break;
        }
    }
    if (!fontLoaded)
    {
        io.Fonts->AddFontDefault();
    }

    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark();
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;

    style.ScaleAllSizes(main_scale);
    style.FontScaleDpi = main_scale;

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // Состояние приложения
    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

    AssigneeManager assigneeManager;
    int aliceId = assigneeManager.addAssignee("Алиса", "Архитектура");
    int bobId = assigneeManager.addAssignee("Борис", "Интерфейс и тесты");

    ProjectManager projectManager;

    auto oopProject = std::make_unique<Project>("Курсовая по ООП", "Десктопный менеджер проектов на C++ и ImGui");
    oopProject->addTask(std::make_unique<SimpleTask>(
        "Проектирование классов", "Task, SimpleTask, DeadlineTask, Project, Assignee", Priority::High, aliceId));
    oopProject->addTask(std::make_unique<DeadlineTask>(
        "Подготовка к сдаче", "Проверить сборку и сценарии работы", Priority::Medium, "15.12.2026", bobId));
    projectManager.addProject(std::move(oopProject));

    auto studyProject = std::make_unique<Project>("Учебные задачи", "Текущие лабораторные и практики");
    studyProject->addTask(std::make_unique<SimpleTask>(
        "Настроить структуру проекта", "Разнести сущности по заголовочным файлам", Priority::Low, aliceId));
    projectManager.addProject(std::move(studyProject));

    size_t selectedProjectIdx = 0;

    // Буферы для создания проекта
    char projectNameBuf[128] = "";
    char projectDescBuf[256] = "";

    // Буферы для создания исполнителя
    char assigneeNameBuf[128] = "";
    char assigneeRoleBuf[128] = "";

    // Буферы и выбор для создания задачи
    char titleBuf[128] = "";
    char descBuf[256] = "";
    char deadlineBuf[64] = "";
    int taskTypeIdx = 0;
    int priorityIdx = 1;
    int newTaskAssigneeIdx = 0;
    int filterAssigneeIdx = 0;

    bool done = false;
    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        if (g_SwapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
        {
            ::Sleep(10);
            continue;
        }
        g_SwapChainOccluded = false;

        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        {
            ImGui::SetNextWindowSize(ImVec2(980.0f * main_scale, 650.0f * main_scale), ImGuiCond_FirstUseEver);
            ImGui::Begin("Project Task Manager");

            if (selectedProjectIdx >= projectManager.size())
            {
                selectedProjectIdx = 0;
            }

            const auto& assignees = assigneeManager.getAssignees();
            int maxTaskAssigneeIdx = static_cast<int>(assignees.size());
            if (newTaskAssigneeIdx > maxTaskAssigneeIdx)
            {
                newTaskAssigneeIdx = 0;
            }
            int maxFilterAssigneeIdx = static_cast<int>(assignees.size()) + 1;
            if (filterAssigneeIdx > maxFilterAssigneeIdx)
            {
                filterAssigneeIdx = 0;
            }

            // Левая колонка: проекты и исполнители
            ImGui::BeginChild("ProjectsPanel", ImVec2(310.0f * main_scale, 0.0f), true);
            ImGui::Text("Проекты (%zu)", projectManager.size());
            ImGui::Separator();

            const auto& projects = projectManager.getProjects();
            bool hasProjectToDelete = false;
            size_t projectToDelete = 0;

            if (ImGui::BeginTable("ProjectsListTable", 2, ImGuiTableFlags_SizingStretchProp))
            {
                ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Delete", ImGuiTableColumnFlags_WidthFixed, (projects.size() > 1) ? 28.0f * main_scale : 0.0f);

                for (size_t i = 0; i < projects.size(); ++i)
                {
                    ImGui::TableNextRow();
                    ImGui::PushID(static_cast<int>(2000 + i));

                    ImGui::TableSetColumnIndex(0);
                    bool isSelected = (i == selectedProjectIdx);
                    char label[256];
                    std::snprintf(label, sizeof(label), "%s (%zu/%zu)",
                        projects[i]->getName().c_str(),
                        projects[i]->getCompletedCount(),
                        projects[i]->getTasks().size());

                    if (ImGui::Selectable(label, isSelected))
                    {
                        selectedProjectIdx = i;
                    }

                    ImGui::TableSetColumnIndex(1);
                    if (projects.size() > 1)
                    {
                        if (ImGui::SmallButton("X"))
                        {
                            projectToDelete = i;
                            hasProjectToDelete = true;
                        }
                    }

                    ImGui::PopID();
                }
                ImGui::EndTable();
            }

            if (hasProjectToDelete)
            {
                projectManager.removeProjectAt(projectToDelete, selectedProjectIdx);
            }

            ImGui::Separator();
            ImGui::Text("Новый проект");
            ImGui::InputText("Название##proj", projectNameBuf, IM_ARRAYSIZE(projectNameBuf));
            ImGui::InputText("Описание##proj", projectDescBuf, IM_ARRAYSIZE(projectDescBuf));

            if (ImGui::Button("Создать проект") && projectNameBuf[0] != '\0')
            {
                selectedProjectIdx = projectManager.addProject(
                    std::make_unique<Project>(projectNameBuf, projectDescBuf));
                projectNameBuf[0] = '\0';
                projectDescBuf[0] = '\0';
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Text("Исполнители (%zu)", assignees.size());

            int assigneeIdToDelete = AssigneeManager::kUnassignedId;

            for (size_t i = 0; i < assignees.size(); ++i)
            {
                ImGui::PushID(static_cast<int>(1000 + i));
                const auto& person = assignees[i];

                if (!person.getRole().empty())
                {
                    ImGui::BulletText("%s — %s", person.getName().c_str(), person.getRole().c_str());
                }
                else
                {
                    ImGui::BulletText("%s", person.getName().c_str());
                }

                ImGui::SameLine();
                if (ImGui::SmallButton("X"))
                {
                    assigneeIdToDelete = person.getId();
                }
                ImGui::PopID();
            }

            if (assigneeIdToDelete != AssigneeManager::kUnassignedId)
            {
                if (assigneeManager.removeAssignee(assigneeIdToDelete))
                {
                    unassignDeletedPerson(projectManager, assigneeIdToDelete);
                    newTaskAssigneeIdx = 0;
                    filterAssigneeIdx = 0;
                }
            }

            ImGui::InputText("Имя##person", assigneeNameBuf, IM_ARRAYSIZE(assigneeNameBuf));
            ImGui::InputText("Роль##person", assigneeRoleBuf, IM_ARRAYSIZE(assigneeRoleBuf));

            if (ImGui::Button("Добавить исполнителя") && assigneeNameBuf[0] != '\0')
            {
                assigneeManager.addAssignee(assigneeNameBuf, assigneeRoleBuf);
                assigneeNameBuf[0] = '\0';
                assigneeRoleBuf[0] = '\0';
            }

            ImGui::EndChild();

            ImGui::SameLine();

            // Правая колонка: задачи выбранного проекта
            ImGui::BeginChild("TasksPanel", ImVec2(0.0f, 0.0f), true);
            Project* currentProject = projectManager.getProject(selectedProjectIdx);

            if (currentProject != nullptr)
            {
                ImGui::Text("Проект: %s", currentProject->getName().c_str());
                if (!currentProject->getDescription().empty())
                {
                    ImGui::TextDisabled("%s", currentProject->getDescription().c_str());
                }

                float progress = currentProject->getProgress();
                char progressLabel[64];
                std::snprintf(progressLabel, sizeof(progressLabel), "Выполнено: %zu из %zu (%.0f%%)",
                    currentProject->getCompletedCount(),
                    currentProject->getTasks().size(),
                    progress * 100.0f);
                ImGui::ProgressBar(progress, ImVec2(-1.0f, 0.0f), progressLabel);

                ImGui::Separator();
                ImGui::Text("Новая задача");

                const char* taskTypes[] = { "Обычная задача", "Задача с дедлайном" };
                const char* priorities[] = { "Низкий", "Средний", "Высокий" };

                ImGui::Combo("Тип", &taskTypeIdx, taskTypes, IM_ARRAYSIZE(taskTypes));

                ImVec4 selectedPrioColor = getPriorityColor(static_cast<Priority>(priorityIdx), false);
                ImGui::PushStyleColor(ImGuiCol_Text, selectedPrioColor);
                ImGui::Combo("Приоритет", &priorityIdx, priorities, IM_ARRAYSIZE(priorities));
                ImGui::PopStyleColor();

                const char* selectedAssigneePreview = (newTaskAssigneeIdx == 0)
                    ? "Не назначен"
                    : assignees[static_cast<size_t>(newTaskAssigneeIdx - 1)].getName().c_str();

                if (ImGui::BeginCombo("Исполнитель", selectedAssigneePreview))
                {
                    if (ImGui::Selectable("Не назначен", newTaskAssigneeIdx == 0))
                    {
                        newTaskAssigneeIdx = 0;
                    }
                    for (size_t i = 0; i < assignees.size(); ++i)
                    {
                        int comboIdx = static_cast<int>(i + 1);
                        if (ImGui::Selectable(assignees[i].getName().c_str(), newTaskAssigneeIdx == comboIdx))
                        {
                            newTaskAssigneeIdx = comboIdx;
                        }
                    }
                    ImGui::EndCombo();
                }

                ImGui::InputText("Название##task", titleBuf, IM_ARRAYSIZE(titleBuf));
                ImGui::InputText("Описание##task", descBuf, IM_ARRAYSIZE(descBuf));

                if (taskTypeIdx == 1)
                {
                    ImGui::InputText("Дедлайн", deadlineBuf, IM_ARRAYSIZE(deadlineBuf));
                }

                if (ImGui::Button("Добавить задачу") && titleBuf[0] != '\0')
                {
                    Priority prio = static_cast<Priority>(priorityIdx);
                    int assignedId = (newTaskAssigneeIdx == 0)
                        ? AssigneeManager::kUnassignedId
                        : assignees[static_cast<size_t>(newTaskAssigneeIdx - 1)].getId();

                    if (taskTypeIdx == 0)
                    {
                        currentProject->addTask(std::make_unique<SimpleTask>(titleBuf, descBuf, prio, assignedId));
                    }
                    else
                    {
                        currentProject->addTask(std::make_unique<DeadlineTask>(titleBuf, descBuf, prio, deadlineBuf, assignedId));
                    }
                    titleBuf[0] = '\0';
                    descBuf[0] = '\0';
                    deadlineBuf[0] = '\0';
                }

                ImGui::Separator();

                const char* filterPreview = "Все исполнители";
                if (filterAssigneeIdx == 1)
                {
                    filterPreview = "Не назначен";
                }
                else if (filterAssigneeIdx >= 2)
                {
                    filterPreview = assignees[static_cast<size_t>(filterAssigneeIdx - 2)].getName().c_str();
                }

                if (ImGui::BeginCombo("Фильтр по исполнителю", filterPreview))
                {
                    if (ImGui::Selectable("Все исполнители", filterAssigneeIdx == 0))
                    {
                        filterAssigneeIdx = 0;
                    }
                    if (ImGui::Selectable("Не назначен", filterAssigneeIdx == 1))
                    {
                        filterAssigneeIdx = 1;
                    }
                    for (size_t i = 0; i < assignees.size(); ++i)
                    {
                        int filterIdx = static_cast<int>(i + 2);
                        if (ImGui::Selectable(assignees[i].getName().c_str(), filterAssigneeIdx == filterIdx))
                        {
                            filterAssigneeIdx = filterIdx;
                        }
                    }
                    ImGui::EndCombo();
                }

                ImGui::Separator();

                auto& tasks = currentProject->getTasks();
                size_t taskToDelete = tasks.size();

                for (size_t i = 0; i < tasks.size(); ++i)
                {
                    int taskAssigneeId = tasks[i]->getAssigneeId();
                    if (filterAssigneeIdx == 1 && taskAssigneeId != AssigneeManager::kUnassignedId)
                    {
                        continue;
                    }
                    if (filterAssigneeIdx >= 2)
                    {
                        int targetId = assignees[static_cast<size_t>(filterAssigneeIdx - 2)].getId();
                        if (taskAssigneeId != targetId)
                        {
                            continue;
                        }
                    }

                    ImGui::PushID(static_cast<int>(i));

                    bool doneFlag = tasks[i]->isCompleted();
                    if (ImGui::Checkbox("##done", &doneFlag))
                    {
                        tasks[i]->setCompleted(doneFlag);
                    }
                    ImGui::SameLine();

                    ImVec4 prioColor = getPriorityColor(tasks[i]->getPriority(), doneFlag);
                    ImGui::TextColored(prioColor, "[%s]", tasks[i]->getPriorityName());
                    ImGui::SameLine();

                    std::string assigneeLabel = assigneeManager.getNameOrDefault(taskAssigneeId);
                    ImGui::Text("[%s] %s (%s) — %s",
                        tasks[i]->getTypeName().c_str(),
                        tasks[i]->getTitle().c_str(),
                        tasks[i]->getMetaInfo().c_str(),
                        assigneeLabel.c_str());

                    if (!tasks[i]->getDescription().empty())
                    {
                        ImGui::Indent(24.0f);
                        ImGui::TextDisabled("%s", tasks[i]->getDescription().c_str());
                        ImGui::Unindent(24.0f);
                    }

                    ImGui::SameLine();
                    if (ImGui::Button("Удалить"))
                    {
                        taskToDelete = i;
                    }

                    ImGui::PopID();
                }

                if (taskToDelete < tasks.size())
                {
                    currentProject->removeTask(taskToDelete);
                }
            }

            ImGui::EndChild();
            ImGui::End();
        }

        // Rendering
        ImGui::Render();
        const float clear_color_with_alpha[4] = { clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        HRESULT hr = g_pSwapChain->Present(1, 0);
        g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED)
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED)
            return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam);
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}
