#pragma once

#include "Task.h"
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Project {
private:
    std::string name;
    std::string description;
    std::vector<std::unique_ptr<Task>> tasks;

public:
    Project(std::string name, std::string description = "")
        : name(std::move(name)), description(std::move(description)) {
    }

    const std::string& getName() const { return name; }
    const std::string& getDescription() const { return description; }
    void setName(std::string newName) { name = std::move(newName); }
    void setDescription(std::string newDesc) { description = std::move(newDesc); }

    void addTask(std::unique_ptr<Task> task) {
        if (task) {
            tasks.push_back(std::move(task));
        }
    }

    void removeTask(size_t index) {
        if (index < tasks.size()) {
            tasks.erase(tasks.begin() + static_cast<std::ptrdiff_t>(index));
        }
    }

    const std::vector<std::unique_ptr<Task>>& getTasks() const {
        return tasks;
    }

    std::vector<std::unique_ptr<Task>>& getTasks() {
        return tasks;
    }

    size_t getCompletedCount() const {
        size_t count = 0;
        for (const auto& task : tasks) {
            if (task && task->isCompleted()) {
                ++count;
            }
        }
        return count;
    }

    float getProgress() const {
        if (tasks.empty()) {
            return 0.0f;
        }
        return static_cast<float>(getCompletedCount()) / static_cast<float>(tasks.size());
    }
};

class ProjectManager {
private:
    std::vector<std::unique_ptr<Project>> projects;

public:
    size_t addProject(std::unique_ptr<Project> project) {
        if (!project) {
            return 0;
        }
        projects.push_back(std::move(project));
        return projects.size() - 1;
    }

    bool removeProjectAt(size_t index, size_t& selectedIndex) {
        if (projects.size() <= 1 || index >= projects.size()) {
            return false;
        }

        projects.erase(projects.begin() + static_cast<std::ptrdiff_t>(index));

        if (selectedIndex > index) {
            --selectedIndex;
        }
        else if (selectedIndex >= projects.size()) {
            selectedIndex = projects.size() - 1;
        }

        return true;
    }

    size_t size() const { return projects.size(); }
    bool empty() const { return projects.empty(); }

    Project* getProject(size_t index) {
        if (index >= projects.size()) {
            return nullptr;
        }
        return projects[index].get();
    }

    const Project* getProject(size_t index) const {
        if (index >= projects.size()) {
            return nullptr;
        }
        return projects[index].get();
    }

    const std::vector<std::unique_ptr<Project>>& getProjects() const {
        return projects;
    }
};
