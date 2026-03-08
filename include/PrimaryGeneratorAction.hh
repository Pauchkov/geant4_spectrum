#pragma once

// Geant4
#include "G4VUserPrimaryGeneratorAction.hh"
#include "globals.hh"  

class G4ParticleGun;
class G4Event;
class G4GenericMessenger;

class PrimaryGeneratorAction final : public G4VUserPrimaryGeneratorAction {
public:
  PrimaryGeneratorAction();
  ~PrimaryGeneratorAction() override;

  void GeneratePrimaries(G4Event* event) override;
  void Print();

  
  void SetEnergy(G4double E);   
  void SetAlpha(G4double a);    

private:
  G4ParticleGun*      fGun = nullptr;
  G4GenericMessenger* fMsg = nullptr;

  G4double fEnergy = 0.; 
  G4double fAlpha  = 0.; 
};
