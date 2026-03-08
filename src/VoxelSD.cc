#include "VoxelSD.hh"
#include "G4Step.hh"
#include "G4SDManager.hh"
#include "G4TouchableHistory.hh"
#include "G4SystemOfUnits.hh"
#include <cassert>

VoxelSD::VoxelSD(const G4String& sdName, const G4String& hcName)
: G4VSensitiveDetector(sdName)
{
  collectionName.push_back(hcName);
}

void VoxelSD::Initialize(G4HCofThisEvent* hce)
{
  fHits = new VoxelHitsCollection(SensitiveDetectorName, collectionName[0]);
  if (fHCID < 0) {
    fHCID = G4SDManager::GetSDMpointer()->GetCollectionID(fHits);
  }
  hce->AddHitsCollection(fHCID, fHits);
  fHits->insert(new VoxelHit()); 
}

G4bool VoxelSD::ProcessHits(G4Step* step, G4TouchableHistory*)
{
  const auto edep = step->GetTotalEnergyDeposit();
  if (edep <= 0.) return false;

  const auto touch = step->GetPreStepPoint()->GetTouchableHandle();
  const int k = touch->GetReplicaNumber(0);
  const int j = touch->GetReplicaNumber(1);
  const int i = touch->GetReplicaNumber(2);

  assert(i>=0 && i<Voxels::NX);
  assert(j>=0 && j<Voxels::NY);
  assert(k>=0 && k<Voxels::NZ);

  auto* vh = (*fHits)[0];
  vh->edep[Voxels::Index(i,j,k)] += edep;
  return true;
}
