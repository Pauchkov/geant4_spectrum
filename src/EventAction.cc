#include "EventAction.hh"
#include "RunAction.hh"

#include "G4Event.hh"
#include "G4SDManager.hh"
#include "G4HCofThisEvent.hh"
#include "G4AnalysisManager.hh"
#include "G4SystemOfUnits.hh"

#include "VoxelSD.hh"
#include "ScreenPixelSD.hh"

EventAction::EventAction(RunAction* runAction)
: fRunAction(runAction)
{}

EventAction::~EventAction() = default;

void EventAction::BeginOfEventAction(const G4Event*)
{
    fEdep = 0.0;
}

void EventAction::EndOfEventAction(const G4Event* event)
{
    auto man = G4AnalysisManager::Instance();
    man->FillNtupleIColumn(0, 0, event->GetEventID());
    man->FillNtupleDColumn(0, 1, fEdep/MeV);
    man->AddNtupleRow(0);

    if (fVoxelHCID < 0) {
        fVoxelHCID = G4SDManager::GetSDMpointer()->GetCollectionID("VoxelSD/VoxelHits");
    }
    auto hce = event->GetHCofThisEvent();
    if (hce && fVoxelHCID >= 0) {
        auto* hc = static_cast<VoxelHitsCollection*>(hce->GetHC(fVoxelHCID));
        if (hc && hc->GetSize() > 0) {
            const auto* vh = (*hc)[0];
            fRunAction->AccumulateVoxelEdep(vh->edep);
        }
    }

    if (fScreenPixelHCID < 0) {
        fScreenPixelHCID = G4SDManager::GetSDMpointer()->GetCollectionID("ScreenPixelSD/ScreenPixelHits");
    }
    if (hce && fScreenPixelHCID >= 0) {
        auto* hc = static_cast<ScreenPixelHitsCollection*>(hce->GetHC(fScreenPixelHCID));
        if (hc && hc->GetSize() > 0) {
            const auto* hit = (*hc)[0];
            fRunAction->AccumulateScreenPixelEdep(hit->edep);
        }
    }
}

void EventAction::AddEdep(G4double edep)
{
    fEdep += edep;
}
