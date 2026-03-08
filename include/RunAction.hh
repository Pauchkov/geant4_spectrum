#ifndef RUNACTION_HH
#define RUNACTION_HH

#include "G4UserRunAction.hh"
#include "globals.hh"
#include <vector>
#include <map>

class G4Run;

class RunAction : public G4UserRunAction {
public:
  RunAction();
  ~RunAction() override;

  void BeginOfRunAction(const G4Run*) override;
  void EndOfRunAction(const G4Run*) override;

  
  void AccumulateVoxelEdep(const std::vector<G4double>& local); 
  void AccumulateScreenPixelEdep(const std::vector<G4double>& local);
  void CountNeutronProcess(const G4String& name);
  void AddNeutronTrackLength(G4double dl);

private:
  
  std::vector<G4double>      fVoxelEdep;          
  std::vector<G4double>      fScreenPixelEdep;
  std::map<G4String,G4long>  fProcCounts;
  G4double                   fNeutronTrackLength = 0.0;

  
  void WriteVoxelCSV_From(const std::vector<G4double>& data, const G4String& file) const;
  void WriteScreenPixelsCSV_From(const std::vector<G4double>& data, const G4String& file) const;
  void GenerateScreenHeatmapFromCSV(const G4String& csvFile, const G4String& outImage) const;
  void WriteProcessCSV_From(const std::map<G4String,G4long>& m, const G4String& file) const;
  void WriteRunSummaryCSV(G4double totalEdep, G4int nEvents, const G4String& file) const;
};

#endif // RUNACTION_HH
