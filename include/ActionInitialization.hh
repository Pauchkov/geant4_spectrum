#pragma once
#include "G4VUserActionInitialization.hh"

class PrimaryGeneratorAction;
class EventAction;
class SteppingAction;
class RunAction;

class ActionInitialization : public G4VUserActionInitialization {
public:
    ActionInitialization() = default;
    ~ActionInitialization() override = default;

    void BuildForMaster() const override;
    void Build() const override;
};
