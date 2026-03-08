#pragma once
#include <G4VUserDetectorConstruction.hh>
#include <globals.hh>

class G4LogicalVolume;
class G4VPhysicalVolume;
class G4Region;

class DetectorConstruction : public G4VUserDetectorConstruction {
public:
    DetectorConstruction();
    ~DetectorConstruction() override = default;

    G4VPhysicalVolume* Construct() override;
    
    void ConstructSDandField() override;

    
    static DetectorConstruction* Instance();
    G4LogicalVolume* GetWorldLV()  const { return worldLV_; }
    G4LogicalVolume* GetSampleLV() const { return sampleLV_; }
    G4Region*        GetSampleRegion() const { return sampleRegion_; }

private:
    
    G4double sbSourceToSample_;
    G4double sbSampleToScreen_;
    G4double sbGeomLength_;
    G4double sbGeomWidth_;
    G4double sbGeomHeight_;
    G4double sbBeamAlpha_;

    
    G4LogicalVolume* worldLV_  = nullptr;
    G4LogicalVolume* sampleLV_ = nullptr;
    G4Region*        sampleRegion_ = nullptr;

    void DefineMaterials() const;
    void ReadParamsFromEnv();
    G4VPhysicalVolume* BuildGeometry();

    static DetectorConstruction* s_instance_;
};
