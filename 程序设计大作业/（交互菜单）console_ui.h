#pragma once

#include "model.h"
#include "pet_engine.h"
#include "pet_store.h"

#include <optional>
#include <string>
#include <vector>

class ConsoleUI {
public:
    ConsoleUI(std::string dataDir,
              std::string reportDir,
              PetStore& store,
              std::optional<Pet> initialPet,
              std::vector<BehaviorRecord> history);

    int run();

private:
    std::string dataDir_;
    std::string reportDir_;
    PetStore& store_;
    std::optional<PetEngine> engine_;

    bool createPetFlow();
    void saveOnExit();
    void saveData();

    void printStatusSummary() const;
    void showStatus() const;
    void performAction(ActionType action);

    void historyMenu();
    void printHistoryRecord(const BehaviorRecord& record) const;
    void listHistory(const std::vector<const BehaviorRecord*>& records,
                     const std::string& title) const;
    void queryHistoryByTurn() const;
    void filterHistoryByAction() const;
    void filterHistoryByState() const;
    void showRecentHistory() const;

    void showStats() const;
    void settingsMenu();
    void renamePet();
    void changeSpecies();
    void changePolicy();
    void comparePolicies() const;
    void adjustAttributes();
    void readoptPet();
    void runSelfTestTool();
};
