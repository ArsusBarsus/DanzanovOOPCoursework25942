#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

class Assignee {
private:
    int id;
    std::string name;
    std::string role;

public:
    Assignee(int id, std::string name, std::string role = "")
        : id(id), name(std::move(name)), role(std::move(role)) {
    }

    int getId() const { return id; }
    const std::string& getName() const { return name; }
    const std::string& getRole() const { return role; }

    void setName(std::string newName) { name = std::move(newName); }
    void setRole(std::string newRole) { role = std::move(newRole); }
};

class AssigneeManager {
private:
    std::vector<Assignee> assignees;
    int nextId = 1;

public:
    static constexpr int kUnassignedId = 0;

    int addAssignee(std::string name, std::string role = "") {
        int id = nextId++;
        assignees.emplace_back(id, std::move(name), std::move(role));
        return id;
    }

    bool removeAssignee(int id) {
        if (id == kUnassignedId) {
            return false;
        }
        for (size_t i = 0; i < assignees.size(); ++i) {
            if (assignees[i].getId() == id) {
                assignees.erase(assignees.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
        }
        return false;
    }

    const std::vector<Assignee>& getAssignees() const {
        return assignees;
    }

    const Assignee* findById(int id) const {
        if (id == kUnassignedId) {
            return nullptr;
        }
        for (const auto& person : assignees) {
            if (person.getId() == id) {
                return &person;
            }
        }
        return nullptr;
    }

    std::string getNameOrDefault(int id) const {
        const Assignee* person = findById(id);
        return person ? person->getName() : "Не назначен";
    }
};
