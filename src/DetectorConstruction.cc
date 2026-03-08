#include "DetectorConstruction.hh"

#include <cstdlib>
#include <string>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <map>
#include <stack>
#include <vector>

#include <G4NistManager.hh>
#include <G4Material.hh>
#include <G4Box.hh>
#include <G4LogicalVolume.hh>
#include <G4PVPlacement.hh>
#include <G4PVReplica.hh>
#include <G4SystemOfUnits.hh>
#include <G4PhysicalConstants.hh>
#include <G4VisAttributes.hh>
#include <G4Colour.hh>
#include <G4Region.hh>
#include <G4SDManager.hh>
#include <G4ios.hh>

#include "VoxelDefs.hh"
#include "VoxelSD.hh"
#include "ScreenPixelDefs.hh"
#include "ScreenPixelSD.hh"

using std::getenv;

DetectorConstruction* DetectorConstruction::s_instance_ = nullptr;


static bool GetEnvDouble(const char* key, double& out)
{
    if (!key) return false;
    const char* v = std::getenv(key);
    if (!v) return false;
    std::string s = v;
    auto notspace = [](unsigned char ch){ return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notspace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notspace).base(), s.end());
    std::replace(s.begin(), s.end(), ',', '.');
    try { out = std::stod(s); return true; } catch (...) { return false; }
}


static bool GetEnvString(const char* key, std::string& out)
{
    if (!key) return false;
    const char* v = std::getenv(key);
    if (!v) return false;
    std::string s = v;
    auto notspace = [](unsigned char ch){ return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notspace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notspace).base(), s.end());
    out = s;
    return !out.empty();
}

namespace {




static bool ParseFormula_(const std::string& fmla, std::map<std::string,int>& out)
{
    auto isUpper = [](char c){ return std::isupper(static_cast<unsigned char>(c)); };
    auto isLower = [](char c){ return std::islower(static_cast<unsigned char>(c)); };
    auto isDigit = [](char c){ return std::isdigit(static_cast<unsigned char>(c)); };

    std::string s;
    s.reserve(fmla.size());
    for (char c : fmla) {
        if (!std::isspace(static_cast<unsigned char>(c))) s.push_back(c);
    }

    auto readInt = [&](std::size_t& i)->int {
        int val = 0; std::size_t start = i;
        while (i < s.size() && isDigit(s[i])) { val = val*10 + (s[i]-'0'); ++i; }
        return (i > start) ? val : 1;
    };

    std::vector<std::map<std::string,int>> stack;
    stack.emplace_back();
    std::size_t i = 0;

    while (i < s.size()) {
        char c = s[i];

        if (c == '.') { ++i; continue; }
        if (c == '(' || c == '[' || c == '{') { stack.emplace_back(); ++i; continue; }
        if (c == ')' || c == ']' || c == '}') {
            ++i;
            int mult = readInt(i);
            auto grp = std::move(stack.back());
            stack.pop_back();
            if (stack.empty()) return false; 
            for (const auto& kv : grp) stack.back()[kv.first] += kv.second * mult;
            continue;
        }

        if (isUpper(c)) {
            std::string sym;
            sym.push_back(c); ++i;
            if (i < s.size() && isLower(s[i])) { sym.push_back(s[i]); ++i; }
            
            if (i < s.size() && isLower(s[i])) { sym.push_back(s[i]); ++i; }
            int n = readInt(i);
            stack.back()[sym] += n;
            continue;
        }

        
        return false;
    }

    if (stack.size() != 1) return false;
    out = std::move(stack.back());
    return !out.empty();
}



static G4Material* MakeMaterialByFormula_(const G4String& uname, const G4String& formula)
{
    std::map<std::string,int> nat;
    if (!ParseFormula_(formula, nat)) return nullptr;

    std::vector<G4String> elms; elms.reserve(nat.size());
    std::vector<G4int>    nums; nums.reserve(nat.size());
    for (const auto& kv : nat) {
        elms.emplace_back(kv.first.c_str());
        nums.emplace_back(kv.second);
    }

    auto nist = G4NistManager::Instance();
    return nist->ConstructNewMaterial(
        uname, elms, nums,
        1.0*g/cm3,               
        false,                   
        kStateSolid, 293.15*kelvin, 1.*atmosphere
    );
}


//   G4SAMPLE_MAT{1,2,3}_FORMULA = "NaCl" | "H2SO4" | "G4_WATER" | ...


static G4Material* BuildSampleMaterialFromEnv_()
{
    struct Comp { G4String formula; double w = 0.0; };
    std::vector<Comp> comps;
    for (int i = 1; i <= 3; ++i) {
        std::string f; double w = 0.0;
        std::string fk = "G4SAMPLE_MAT" + std::to_string(i) + "_FORMULA";
        std::string wk = "G4SAMPLE_MAT" + std::to_string(i) + "_W";
        if (GetEnvString(fk.c_str(), f)) {
            GetEnvDouble(wk.c_str(), w);
            if (w > 0.0) comps.push_back({ G4String(f.c_str()), w });
        }
    }
    if (comps.empty()) return nullptr;

    
    double sumw = 0.0; for (auto& c : comps) sumw += c.w;
    if (sumw <= 0.0) return nullptr;
    for (auto& c : comps) c.w /= sumw;

    
    double rho_gcm3 = 2.33;
    (void)GetEnvDouble("G4SAMPLE_RHO_G_CM3", rho_gcm3);
    const G4double rho = rho_gcm3 * g/cm3;

    
    std::vector<G4Material*> mats; mats.reserve(comps.size());
    for (std::size_t i = 0; i < comps.size(); ++i) {
        const auto& c = comps[i];
        G4Material* m = nullptr;

        const std::string cf = c.formula; 
        if (cf.size() >= 3 && cf.rfind("G4_", 0) == 0) {
            m = G4NistManager::Instance()->FindOrBuildMaterial(c.formula);
        } else {
            G4String uname = "Comp_" + G4String(std::to_string(i+1)) + "_" + c.formula;
            m = MakeMaterialByFormula_(uname, c.formula);
        }
        if (!m) return nullptr;
        mats.push_back(m);
    }

    
    auto mix = new G4Material("SampleMix", rho, (G4int)mats.size(), kStateSolid);
    for (std::size_t i = 0; i < mats.size(); ++i) {
        mix->AddMaterial(mats[i], comps[i].w); 
    }
    return mix;
}

} // namespace

DetectorConstruction::DetectorConstruction()
: sbSourceToSample_(15*cm)
, sbSampleToScreen_(3*cm)
, sbGeomLength_(4*cm)
, sbGeomWidth_(3*cm)
, sbGeomHeight_(3*cm)
, sbBeamAlpha_(0.*deg)
{
    s_instance_ = this;
}

DetectorConstruction* DetectorConstruction::Instance() { return s_instance_; }

void DetectorConstruction::DefineMaterials() const
{
    auto nist = G4NistManager::Instance();
    nist->FindOrBuildMaterial("G4_AIR");
    nist->FindOrBuildMaterial("G4_Si");
    nist->FindOrBuildMaterial("G4_PLASTIC_SC_VINYLTOLUENE");
    
}

void DetectorConstruction::ReadParamsFromEnv()
{
    
    double v;
    if (GetEnvDouble("G4SAMPLE_L_CM", v)) sbGeomLength_ = v*cm;
    else if (GetEnvDouble("SB_GEOM_L", v)) sbGeomLength_ = v*cm;

    if (GetEnvDouble("G4SAMPLE_W_CM", v)) sbGeomWidth_ = v*cm;
    else if (GetEnvDouble("SB_GEOM_W", v)) sbGeomWidth_ = v*cm;

    if (GetEnvDouble("G4SAMPLE_H_CM", v)) sbGeomHeight_ = v*cm;
    else if (GetEnvDouble("SB_GEOM_H", v)) sbGeomHeight_ = v*cm;

    if (GetEnvDouble("G4SRC_TO_SAMP_CM", v)) sbSourceToSample_ = v*cm;
    else if (GetEnvDouble("SB_SRC_TO_SMP", v)) sbSourceToSample_ = v*cm;

    if (GetEnvDouble("G4SAMP_TO_SCR_CM", v)) sbSampleToScreen_ = v*cm;
    else if (GetEnvDouble("SB_SMP_TO_SCR", v)) sbSampleToScreen_ = v*cm;

    if (GetEnvDouble("G4BEAM_ALPHA_DEG", v)) sbBeamAlpha_ = v*deg;
    else if (GetEnvDouble("SB_ALPHA_DEG", v)) sbBeamAlpha_ = v*deg;

    G4cout << "[DetectorConstruction] Params:"
           << "  L=" << sbGeomLength_/cm << " cm"
           << "  W=" << sbGeomWidth_/cm  << " cm"
           << "  H=" << sbGeomHeight_/cm << " cm"
           << "  Src→Samp=" << sbSourceToSample_/cm << " cm"
           << "  Samp→Scr=" << sbSampleToScreen_/cm << " cm"
           << "  alpha=" << sbBeamAlpha_/deg << " deg"
           << G4endl;
}

G4VPhysicalVolume* DetectorConstruction::BuildGeometry()
{
    DefineMaterials();
    ReadParamsFromEnv();

    auto nist = G4NistManager::Instance();
    auto air       = nist->FindOrBuildMaterial("G4_AIR");

    
    G4Material* sampleMat = BuildSampleMaterialFromEnv_();
    if (!sampleMat) sampleMat = nist->FindOrBuildMaterial("G4_Si");

    G4cout << "\n[Material] Sample = " << sampleMat->GetName()
       << ", rho = " << sampleMat->GetDensity()/(g/cm3) << " g/cm3"
       << ", components = " << sampleMat->GetNumberOfElements() << G4endl;


if (const G4double* w = sampleMat->GetFractionVector()) {
  for (size_t i = 0; i < sampleMat->GetNumberOfElements(); ++i) {
    
    G4cout << "  - " << sampleMat->GetElement(i)->GetName()
           << " : " << 100.0 * w[i] << " % (by mass)" << G4endl;
  }
}

    // --- World ---
    const auto worldSize = 2.0*(sbSourceToSample_ + sbSampleToScreen_ + sbGeomLength_);
    auto worldBox = new G4Box("World", worldSize, worldSize, worldSize);
    worldLV_ = new G4LogicalVolume(worldBox, air, "WorldLV");
    auto worldPV = new G4PVPlacement(nullptr, {}, worldLV_, "WorldPV", nullptr, false, 0);
    worldLV_->SetVisAttributes(G4VisAttributes::GetInvisible()); 

    
    auto sampleBox = new G4Box("Sample",
                               0.5*sbGeomLength_, 0.5*sbGeomWidth_, 0.5*sbGeomHeight_);
    sampleLV_ = new G4LogicalVolume(sampleBox, sampleMat, "SampleLV");
    const auto samplePos = G4ThreeVector(sbSourceToSample_, 0, 0);
    new G4PVPlacement(nullptr, samplePos, sampleLV_, "SamplePV", worldLV_, false, 0);

    
    sampleRegion_ = new G4Region("SampleRegion");
    sampleRegion_->AddRootLogicalVolume(sampleLV_);

    
    {
      auto visSample = new G4VisAttributes(G4Colour(0.85,0.92,1.0,1.0));
      visSample->SetForceSolid(true);
      sampleLV_->SetVisAttributes(visSample);
    }

    
    {
      const G4double distFromSource = sbSourceToSample_ + sbSampleToScreen_;
      const G4double minSide = 1.0*cm;
      const G4double sideNeeded = std::max(minSide,
                                  2.0*distFromSource*std::tan(std::max(1e-9, sbBeamAlpha_/2.0))*1.05);
      const G4double thick = 5.0*mm;
      const G4double pixelPitch = 2.0*mm;
      const G4int nPixY = std::max(1, static_cast<G4int>(std::ceil(sideNeeded / pixelPitch)));
      const G4int nPixZ = nPixY;
      const G4double side = nPixY * pixelPitch;

      ScreenPixels::Configure(nPixY, nPixZ, pixelPitch, side);

      auto screenMat   = nist->FindOrBuildMaterial("G4_PLASTIC_SC_VINYLTOLUENE");
      auto screenSolid = new G4Box("ScreenSolid", thick/2.0, side/2.0, side/2.0);
      auto screenLV    = new G4LogicalVolume(screenSolid, screenMat, "ScreenLV");
      new G4PVPlacement(nullptr, {distFromSource, 0., 0.}, screenLV, "ScreenPV",
                        worldLV_, false, 0, true);

      auto screenYSliceSolid = new G4Box("ScreenYSliceSolid",
                                         thick/2.0, side/(2.0*nPixY), side/2.0);
      auto screenYSliceLV = new G4LogicalVolume(screenYSliceSolid, screenMat, "ScreenYSliceLV");
      new G4PVReplica("ScreenYSlicePV", screenYSliceLV, screenLV, kYAxis, nPixY, side/nPixY);

      auto screenPixelSolid = new G4Box("ScreenPixelSolid",
                                        thick/2.0, side/(2.0*nPixY), side/(2.0*nPixZ));
      auto screenPixelLV = new G4LogicalVolume(screenPixelSolid, screenMat, "ScreenPixelLV");
      new G4PVReplica("ScreenPixelPV", screenPixelLV, screenYSliceLV, kZAxis, nPixZ, side/nPixZ);

      auto visScreen = new G4VisAttributes(G4Colour(0.70, 0.70, 0.75, 1.0));
      visScreen->SetForceSolid(true);
      screenLV->SetVisAttributes(visScreen);
      screenYSliceLV->SetVisAttributes(G4VisAttributes::GetInvisible());
      screenPixelLV->SetVisAttributes(G4VisAttributes::GetInvisible());
    }

    
    auto xSliceBox = new G4Box("XSlice",
                               0.5*sbGeomLength_/Voxels::NX,
                               0.5*sbGeomWidth_,
                               0.5*sbGeomHeight_);
    auto xSliceLV  = new G4LogicalVolume(xSliceBox, sampleMat, "XSliceLV");
    new G4PVReplica("XSlicePV", xSliceLV, sampleLV_, kXAxis, Voxels::NX, sbGeomLength_/Voxels::NX);

    auto xySliceBox = new G4Box("XYSlice",
                                0.5*sbGeomLength_/Voxels::NX,
                                0.5*sbGeomWidth_/Voxels::NY,
                                0.5*sbGeomHeight_);
    auto xySliceLV  = new G4LogicalVolume(xySliceBox, sampleMat, "XYSliceLV");
    new G4PVReplica("XYSlicePV", xySliceLV, xSliceLV, kYAxis, Voxels::NY, sbGeomWidth_/Voxels::NY);

    auto voxelBox = new G4Box("Voxel",
                              0.5*sbGeomLength_/Voxels::NX,
                              0.5*sbGeomWidth_/Voxels::NY,
                              0.5*sbGeomHeight_/Voxels::NZ);
    auto voxelLV  = new G4LogicalVolume(voxelBox, sampleMat, "VoxelLV");
    new G4PVReplica("VoxelPV", voxelLV, xySliceLV, kZAxis, Voxels::NZ, sbGeomHeight_/Voxels::NZ);

    
    xSliceLV->SetVisAttributes(G4VisAttributes::GetInvisible());
    xySliceLV->SetVisAttributes(G4VisAttributes::GetInvisible());
    voxelLV->SetVisAttributes(G4VisAttributes::GetInvisible());

    
    return worldPV;
}

void DetectorConstruction::ConstructSDandField()
{
    
    auto sdman   = G4SDManager::GetSDMpointer();
    auto voxelSD = new VoxelSD("VoxelSD", "VoxelHits");
    auto screenSD = new ScreenPixelSD("ScreenPixelSD", "ScreenPixelHits");
    sdman->AddNewDetector(voxelSD);
    sdman->AddNewDetector(screenSD);

    
    SetSensitiveDetector("VoxelLV", voxelSD);
    SetSensitiveDetector("ScreenPixelLV", screenSD);
}

G4VPhysicalVolume* DetectorConstruction::Construct()
{
    return BuildGeometry();
}
