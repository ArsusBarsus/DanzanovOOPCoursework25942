#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

enum class Priority {
    Low = 0,
    Medium = 1,
    High = 2
};

inline const char* getPriorityName(Priority priority) {
    switch (priority) {
    case Priority::Low:    return "Низкий";
    case Priority::Medium: return "Средний";
    case Priority::High:   return "Высокий";
    default:               return "Средний";
    }
}

// Абстрактный базовый класс задачи
class Task {
protected:
    std::string title;
    std::string description;
    Priority priority;
    int assigneeId = 0;
    bool completed = false;

public:
    Task(std::string title, std::string description, Priority priority, int assigneeId = 0)
        : title(std::move(title)),
        description(std::move(description)),
        priority(priority),
        assigneeId(assigneeId) {
    }

    virtual ~Task() = default;

    virtual std::string getTypeName() const = 0;
    virtual std::string getMetaInfo() const = 0;

    const std::string& getTitle() const { return title; }
    const std::string& getDescription() const { return description; }
    Priority getPriority() const { return priority; }
    const char* getPriorityName() const { return ::getPriorityName(priority); }
    int getAssigneeId() const { return assigneeId; }
    bool isCompleted() const { return completed; }

    void setAssigneeId(int id) { assigneeId = id; }
    void setCompleted(bool value) { completed = value; }
};

// Обычная задача
class SimpleTask final : public Task {
public:
    SimpleTask(std::string title, std::string description, Priority priority, int assigneeId = 0)
        : Task(std::move(title), std::move(description), priority, assigneeId) {
    }

    std::string getTypeName() const override { return "Задача"; }
    std::string getMetaInfo() const override { return "Без срока"; }
};

// Задача с дедлайном
class DeadlineTask final : public Task {
private:
    std::string deadline;

public:
    DeadlineTask(std::string title, std::string description, Priority priority, std::string deadline, int assigneeId = 0)
        : Task(std::move(title), std::move(description), priority, assigneeId),
        deadline(std::move(deadline)) {
    }

    std::string getTypeName() const override { return "Дедлайн"; }
    std::string getMetaInfo() const override {
        return deadline.empty() ? "Срок не указан" : ("До: " + deadline);
    }
};

// Менеджер задач
class TaskManager {
private:
    std::vector<std::unique_ptr<Task>> tasks;

public:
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
};
