#pragma once
#include "G4VSensitiveDetector.hh"
#include "G4THitsCollection.hh"
#include "G4VHit.hh"
#include "G4ThreeVector.hh"
#include "VoxelDefs.hh"
#include <vector>

class VoxelHit : public G4VHit {
public:
  VoxelHit() : edep(Voxels::Size(), 0.0) {}
  ~VoxelHit() override = default;
  std::vector<G4double> edep;
};

using VoxelHitsCollection = G4THitsCollection<VoxelHit>;

class VoxelSD : public G4VSensitiveDetector {
public:
  VoxelSD(const G4String& sdName, const G4String& hcName);
  ~VoxelSD() override = default;

  void Initialize(G4HCofThisEvent* hce) override;
  G4bool ProcessHits(G4Step* step, G4TouchableHistory*) override;

  G4int GetHCID() const { return fHCID; }

private:
  VoxelHitsCollection* fHits = nullptr;
  G4int fHCID = -1;
};
