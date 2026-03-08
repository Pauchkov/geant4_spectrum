#include "ScreenPixelSD.hh"

#include "G4SDManager.hh"
#include "G4Step.hh"
#include "G4TouchableHistory.hh"
#include <cassert>

ScreenPixelSD::ScreenPixelSD(const G4String& sdName, const G4String& hcName)
: G4VSensitiveDetector(sdName)
{
  collectionName.push_back(hcName);
}

void ScreenPixelSD::Initialize(G4HCofThisEvent* hce)
{
  fHits = new ScreenPixelHitsCollection(SensitiveDetectorName, collectionName[0]);
  if (fHCID < 0) {
    fHCID = G4SDManager::GetSDMpointer()->GetCollectionID(fHits);
  }
  hce->AddHitsCollection(fHCID, fHits);
  fHits->insert(new ScreenPixelHit());
}

G4bool ScreenPixelSD::ProcessHits(G4Step* step, G4TouchableHistory*)
{
  const G4double signal = step->GetTotalEnergyDeposit();
  if (signal <= 0.) return false;

  const auto touch = step->GetPreStepPoint()->GetTouchableHandle();
  const int iz = touch->GetReplicaNumber(0);
  const int iy = touch->GetReplicaNumber(1);

  assert(iy >= 0 && iy < ScreenPixels::NY);
  assert(iz >= 0 && iz < ScreenPixels::NZ);

  auto* hit = (*fHits)[0];
  hit->edep[ScreenPixels::Index(iy, iz)] += signal;
  return true;
}
