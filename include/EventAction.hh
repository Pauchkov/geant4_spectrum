#ifndef EventAction_h
#define EventAction_h

#include "G4UserEventAction.hh"
#include "globals.hh"

class G4Event;
class RunAction;

class EventAction : public G4UserEventAction {
public:
    explicit EventAction(RunAction* runAction);
    ~EventAction() override;

    void BeginOfEventAction(const G4Event*) override;
    void EndOfEventAction(const G4Event*) override;

    void AddEdep(G4double edep);

private:
    RunAction* fRunAction = nullptr;
    G4double   fEdep = 0.0;
    int        fVoxelHCID = -1;
    int        fScreenPixelHCID = -1;
};

#endif // EventAction_h
