#pragma once

#include "G4VSensitiveDetector.hh"
#include "G4THitsCollection.hh"
#include "G4VHit.hh"
#include "ScreenPixelDefs.hh"
#include <vector>

class ScreenPixelHit : public G4VHit {
public:
  ScreenPixelHit() : edep(ScreenPixels::Size(), 0.0) {}
  ~ScreenPixelHit() override = default;
  std::vector<G4double> edep;
};

using ScreenPixelHitsCollection = G4THitsCollection<ScreenPixelHit>;

class ScreenPixelSD : public G4VSensitiveDetector {
public:
  ScreenPixelSD(const G4String& sdName, const G4String& hcName);
  ~ScreenPixelSD() override = default;

  void Initialize(G4HCofThisEvent* hce) override;
  G4bool ProcessHits(G4Step* step, G4TouchableHistory*) override;

private:
  ScreenPixelHitsCollection* fHits = nullptr;
  G4int fHCID = -1;
};
