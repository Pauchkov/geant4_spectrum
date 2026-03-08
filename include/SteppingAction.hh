#ifndef SteppingAction_h
#define SteppingAction_h

#include "G4UserSteppingAction.hh"
#include "globals.hh"

class EventAction;
class RunAction;

class SteppingAction : public G4UserSteppingAction {
public:
    SteppingAction(EventAction* eventAction, RunAction* runAction);
    ~SteppingAction() override;

    void UserSteppingAction(const G4Step* step) override;

private:
    EventAction* fEventAction = nullptr;
    RunAction*   fRunAction   = nullptr;

    void RecordBoundaryCrossing_(const G4Step* step);
    void UpdateNeutronTallies_(const G4Step* step);
};

#endif // SteppingAction_h
