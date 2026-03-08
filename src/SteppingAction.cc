#include "SteppingAction.hh"
#include "EventAction.hh"
#include "RunAction.hh"
#include "DetectorConstruction.hh"

#include "G4Step.hh"
#include "G4Track.hh"
#include "G4RunManager.hh"
#include "G4AnalysisManager.hh"
#include "G4SystemOfUnits.hh"
#include "G4VPhysicalVolume.hh"
#include "G4LogicalVolume.hh"
#include "G4Region.hh"

SteppingAction::SteppingAction(EventAction* eventAction, RunAction* runAction)
: fEventAction(eventAction), fRunAction(runAction)
{}

SteppingAction::~SteppingAction() = default;

void SteppingAction::UserSteppingAction(const G4Step* step)
{
    const auto edep = step->GetTotalEnergyDeposit();
    if (edep>0.) fEventAction->AddEdep(edep);

    UpdateNeutronTallies_(step);

    if (step->GetPostStepPoint()->GetStepStatus() == fGeomBoundary) {
        RecordBoundaryCrossing_(step);
    }
}

void SteppingAction::UpdateNeutronTallies_(const G4Step* step)
{
    auto track = step->GetTrack();
    if (track->GetDefinition()->GetParticleName() != "neutron") return;

    auto preLV = step->GetPreStepPoint()->GetTouchableHandle()->GetVolume()->GetLogicalVolume();
    auto sampleRegion = DetectorConstruction::Instance()->GetSampleRegion();
    if (preLV->GetRegion() != sampleRegion) return;

    fRunAction->AddNeutronTrackLength(step->GetStepLength());

    auto proc = step->GetPostStepPoint()->GetProcessDefinedStep();
    if (proc) fRunAction->CountNeutronProcess(proc->GetProcessName());
}

void SteppingAction::RecordBoundaryCrossing_(const G4Step* step)
{
    auto preVol  = step->GetPreStepPoint()->GetPhysicalVolume();
    auto postVol = step->GetPostStepPoint()->GetPhysicalVolume();
    if (!preVol) return;

    auto sampleRegion = DetectorConstruction::Instance()->GetSampleRegion();
    auto preLV = preVol->GetLogicalVolume();
    const bool preInSample  = (preLV->GetRegion() == sampleRegion);
    const bool postInSample = (postVol && postVol->GetLogicalVolume()->GetRegion() == sampleRegion);

    if (preInSample && !postInSample) {
        auto man  = G4AnalysisManager::Instance();
        const auto* trk  = step->GetTrack();
        const auto* post = step->GetPostStepPoint();
        const auto& p = post->GetMomentumDirection();
        const auto& x = post->GetPosition();
        const auto evt = G4RunManager::GetRunManager()->GetCurrentEvent()->GetEventID();

        man->FillNtupleIColumn(1, 0, evt);
        man->FillNtupleIColumn(1, 1, trk->GetDefinition()->GetPDGEncoding());
        man->FillNtupleDColumn(1, 2, post->GetKineticEnergy()/MeV);
        man->FillNtupleDColumn(1, 3, p.x());
        man->FillNtupleDColumn(1, 4, p.y());
        man->FillNtupleDColumn(1, 5, p.z());
        man->FillNtupleDColumn(1, 6, x.x()/mm);
        man->FillNtupleDColumn(1, 7, x.y()/mm);
        man->FillNtupleDColumn(1, 8, x.z()/mm);
        man->AddNtupleRow(1);
    }
}
