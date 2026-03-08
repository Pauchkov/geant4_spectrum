#include "PrimaryGeneratorAction.hh"

#include "G4ParticleGun.hh"
#include "G4ParticleTable.hh"
#include "G4ParticleDefinition.hh"
#include "G4GenericMessenger.hh"
#include "G4SystemOfUnits.hh"
#include "G4PhysicalConstants.hh"
#include "Randomize.hh"

#include <cmath>
#include <algorithm>

PrimaryGeneratorAction::PrimaryGeneratorAction()
: fEnergy(2.45*MeV), fAlpha(0.*deg)
{
  fGun = new G4ParticleGun(1);
  fGun->SetParticleDefinition(G4ParticleTable::GetParticleTable()->FindParticle("neutron"));
  fGun->SetParticleEnergy(fEnergy);
  fGun->SetParticlePosition({0,0,0});
  fGun->SetParticleMomentumDirection({1,0,0}); // +X

  
  fMsg = new G4GenericMessenger(this, "/src/", "Primary source controls");

  fMsg->DeclareMethodWithUnit("energy", "MeV",
        &PrimaryGeneratorAction::SetEnergy,
        "Set neutron kinetic energy (default MeV).");

  fMsg->DeclareMethodWithUnit("alpha", "deg",
        &PrimaryGeneratorAction::SetAlpha,
        "Full cone angle (±alpha/2) around +X in degrees.");
}

PrimaryGeneratorAction::~PrimaryGeneratorAction()
{
  delete fMsg;
  delete fGun;
}

void PrimaryGeneratorAction::SetEnergy(G4double E)
{
  fEnergy = E;
  fGun->SetParticleEnergy(fEnergy);
}

void PrimaryGeneratorAction::SetAlpha(G4double a)
{
  fAlpha = a;
}

void PrimaryGeneratorAction::GeneratePrimaries(G4Event* event)
{
  if (fAlpha <= 0.) {
    fGun->SetParticleMomentumDirection({1,0,0});
  } else {
    const G4double half = 0.5*fAlpha;
    
    const G4double u = G4UniformRand();
    const G4double cosT = 1. - u*(1. - std::cos(half));
    const G4double sinT = std::sqrt(std::max(0., 1. - cosT*cosT));
    const G4double phi  = 2.*CLHEP::pi * G4UniformRand();

    const G4double dx =  cosT;
    const G4double dy =  sinT * std::cos(phi);
    const G4double dz =  sinT * std::sin(phi);

    fGun->SetParticleMomentumDirection({dx, dy, dz});
  }
  fGun->GeneratePrimaryVertex(event);
}

void PrimaryGeneratorAction::Print()
{
  G4cout << "[PrimaryGenerator] E = " << fEnergy/MeV << " MeV, "
         << "alpha(full) = " << fAlpha/deg << " deg (±" << (0.5*fAlpha)/deg
         << " deg), axis = +X" << G4endl;
}
