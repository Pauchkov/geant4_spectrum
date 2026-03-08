#include "RunAction.hh"

#include "G4Run.hh"
#include "G4RunManager.hh"
#include "G4AnalysisManager.hh"
#include "G4AutoLock.hh"
#include "G4Threading.hh"
#include "G4SystemOfUnits.hh"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <filesystem>
#include <regex>
#include <algorithm>
#include <cstdlib>

#include "VoxelDefs.hh"
#include "ScreenPixelDefs.hh"


namespace {
  std::map<G4String,G4long>  gProcSum;
  G4double                   gTrackLen = 0.0;
  std::vector<G4double>      gScreenPixelSum;

  G4Mutex gAggMutex = G4MUTEX_INITIALIZER;

  inline G4double SumVector(const std::vector<G4double>& v) {
    G4double s = 0.0;
    for (auto x : v) s += x;
    return s;
  }

  
  std::vector<std::filesystem::path> FindThreadVoxelCSV()
  {
    static const std::regex pat(R"(voxels_t\d+\.csv)");
    std::vector<std::filesystem::path> out;
    for (const auto& de : std::filesystem::directory_iterator(std::filesystem::current_path())) {
      if (!de.is_regular_file()) continue;
      const auto name = de.path().filename().string();
      if (std::regex_match(name, pat)) out.push_back(de.path());
    }
    return out;
  }

  
  void SumVoxelsFromCSVFiles(const std::vector<std::filesystem::path>& files,
                             std::vector<G4double>& sumMeV)
  {
    sumMeV.assign(Voxels::Size(), 0.0);
    for (const auto& p : files) {
      std::ifstream f(p);
      if (!f) continue;

      std::string line;
      
      if (std::getline(f, line)) {
        if (line.rfind("i,j,k,edep_MeV", 0) != 0) {
          
          std::stringstream ss; ss << line << "\n" << f.rdbuf();
          f.close();
          std::string all = ss.str();
          std::istringstream ff(all);
          
          std::string ll;
          while (std::getline(ff, ll)) {
            if (ll.empty()) continue;
            std::istringstream row(ll);
            std::string tok;
            int i=0,j=0,k=0;
            double eMeV=0.0;

            if (!std::getline(row, tok, ',')) continue; i = std::stoi(tok);
            if (!std::getline(row, tok, ',')) continue; j = std::stoi(tok);
            if (!std::getline(row, tok, ',')) continue; k = std::stoi(tok);
            if (!std::getline(row, tok, ',')) continue; eMeV = std::stod(tok);

            const auto idx = Voxels::Index(i,j,k);
            sumMeV[idx] += eMeV;
          }
          continue; 
        }
      }
      
      while (std::getline(f, line)) {
        if (line.empty()) continue;
        std::istringstream row(line);
        std::string tok;
        int i=0,j=0,k=0;
        double eMeV=0.0;

        if (!std::getline(row, tok, ',')) continue; i = std::stoi(tok);
        if (!std::getline(row, tok, ',')) continue; j = std::stoi(tok);
        if (!std::getline(row, tok, ',')) continue; k = std::stoi(tok);
        if (!std::getline(row, tok, ',')) continue; eMeV = std::stod(tok);

        const auto idx = Voxels::Index(i,j,k);
        sumMeV[idx] += eMeV;
      }
    }
  }
}
// --------------------------------------------------------------------

RunAction::RunAction()
{
  fVoxelEdep.assign(Voxels::Size(), 0.0);

  auto man = G4AnalysisManager::Instance();
  man->SetVerboseLevel(0);
  man->SetDefaultFileType("root");
  man->SetNtupleMerging(true);

  
  man->CreateNtuple("events", "Per-event summary");
  man->CreateNtupleIColumn("eventID");
  man->CreateNtupleDColumn("edep_MeV");
  man->FinishNtuple();

  
  man->CreateNtuple("outgoing", "Particles leaving the sample");
  man->CreateNtupleIColumn("eventID");
  man->CreateNtupleIColumn("pdg");
  man->CreateNtupleDColumn("ekin_MeV");
  man->CreateNtupleDColumn("dir_x");
  man->CreateNtupleDColumn("dir_y");
  man->CreateNtupleDColumn("dir_z");
  man->CreateNtupleDColumn("pos_x_mm");
  man->CreateNtupleDColumn("pos_y_mm");
  man->CreateNtupleDColumn("pos_z_mm");
  man->FinishNtuple();
}

RunAction::~RunAction() = default;

void RunAction::BeginOfRunAction(const G4Run*)
{
  fVoxelEdep.assign(Voxels::Size(), 0.0);
  fScreenPixelEdep.assign(ScreenPixels::Size(), 0.0);
  fProcCounts.clear();
  fNeutronTrackLength = 0.0;

  if (G4Threading::IsMasterThread()) {
    G4AutoLock lock(&gAggMutex);
    gProcSum.clear();
    gTrackLen = 0.0;
    gScreenPixelSum.assign(ScreenPixels::Size(), 0.0);
  }

  auto man = G4AnalysisManager::Instance();
  man->OpenFile("analysis"); // -> analysis.root (merge ntuple)

  
  if (!G4Threading::IsMasterThread()) {
    const auto tid = G4Threading::G4GetThreadId();
    std::ostringstream fn; fn << "voxels_t" << tid << ".csv";
    std::ofstream f(fn.str());
    f << "i,j,k,edep_MeV\n"; 
  }
}

void RunAction::EndOfRunAction(const G4Run* run)
{
  const bool isMaster = G4Threading::IsMasterThread();

  
  if (!isMaster) {
    const auto tid = G4Threading::G4GetThreadId(); // 0..N-1
    std::ostringstream fn;
    fn << "voxels_t" << tid << ".csv";
    WriteVoxelCSV_From(fVoxelEdep, fn.str().c_str());

    const G4double localEdep = SumVector(fVoxelEdep);
    {
      G4AutoLock lock(&gAggMutex);
      for (const auto& kv : fProcCounts) gProcSum[kv.first] += kv.second;
      gTrackLen += fNeutronTrackLength;
      if (gScreenPixelSum.size() != fScreenPixelEdep.size()) {
        gScreenPixelSum.assign(fScreenPixelEdep.size(), 0.0);
      }
      for (std::size_t i = 0; i < fScreenPixelEdep.size(); ++i) {
        gScreenPixelSum[i] += fScreenPixelEdep[i];
      }
    }

    G4cout << "[RunAction][t" << tid << "] local voxel sum = "
           << localEdep/MeV << " MeV, local trackLen = " << fNeutronTrackLength/mm
           << " mm" << G4endl;
    return;
  }

  
  auto man = G4AnalysisManager::Instance();
  man->Write();
  man->CloseFile();

  
  const auto files = FindThreadVoxelCSV();
  std::vector<G4double> sumMeV;
  if (!files.empty()) {
    SumVoxelsFromCSVFiles(files, sumMeV);
    WriteVoxelCSV_From(sumMeV, "voxels.csv");
  } else {
    
    WriteVoxelCSV_From(fVoxelEdep, "voxels.csv");
  }

  
  WriteProcessCSV_From(gProcSum, "process_counts.csv");
  const auto& screenData = G4Threading::IsMultithreadedApplication() ? gScreenPixelSum : fScreenPixelEdep;
  WriteScreenPixelsCSV_From(screenData, "screen_pixels.csv");
  GenerateScreenHeatmapFromCSV("screen_pixels.csv", "screen_pixels_heatmap.png");

  const G4int nEvents = run->GetNumberOfEvent();
  const G4double totalEdepMeV = files.empty() ? SumVector(fVoxelEdep)/MeV
                                              : SumVector(sumMeV); 
  WriteRunSummaryCSV(totalEdepMeV*MeV, nEvents, "edep_summary.csv"); 

  G4cout << "[RunAction] Events = " << nEvents
         << "  total Edep = " << totalEdepMeV << " MeV"
         << "  avg per neutron = " << (nEvents>0 ? (totalEdepMeV/nEvents) : 0.) << " MeV"
         << "  neutron track length sum = " << gTrackLen/mm << " mm"
         << G4endl;
}

void RunAction::AccumulateVoxelEdep(const std::vector<G4double>& local)
{
  const auto N = fVoxelEdep.size();
  if (local.size() != N) return;
  for (std::size_t i=0;i<N;++i) fVoxelEdep[i] += local[i];
}

void RunAction::AccumulateScreenPixelEdep(const std::vector<G4double>& local)
{
  const auto n = fScreenPixelEdep.size();
  if (local.size() != n) return;
  for (std::size_t i = 0; i < n; ++i) fScreenPixelEdep[i] += local[i];
}

void RunAction::AddNeutronTrackLength(G4double dl)
{
  fNeutronTrackLength += dl;
}

void RunAction::CountNeutronProcess(const G4String& name)
{
  fProcCounts[name] += 1;
}

void RunAction::WriteVoxelCSV_From(const std::vector<G4double>& data, const G4String& file) const
{
  std::ofstream f(file);
  f << "i,j,k,edep_MeV\n";
  for (int i=0;i<Voxels::NX;++i)
    for (int j=0;j<Voxels::NY;++j)
      for (int k=0;k<Voxels::NZ;++k) {
        const auto idx = Voxels::Index(i,j,k);
        
        
        const G4double eMeV = data[idx]/MeV;
        f << i << "," << j << "," << k << "," << std::setprecision(12) << eMeV << "\n";
      }
  f.close();
  G4cout << "[RunAction] Wrote " << file << " (" << Voxels::Size() << " cells)" << G4endl;
}

void RunAction::WriteScreenPixelsCSV_From(const std::vector<G4double>& data, const G4String& file) const
{
  std::ofstream f(file);
  f << "iy,iz,edep_MeV\n";
  const auto n = std::min(data.size(), ScreenPixels::Size());
  for (int iy = 0; iy < ScreenPixels::NY; ++iy) {
    for (int iz = 0; iz < ScreenPixels::NZ; ++iz) {
      const auto idx = ScreenPixels::Index(iy, iz);
      const G4double eMeV = (idx < n) ? (data[idx] / MeV) : 0.0;
      f << iy << "," << iz << "," << std::setprecision(12) << eMeV << "\n";
    }
  }
  f.close();
  G4cout << "[RunAction] Wrote " << file << " (" << ScreenPixels::Size() << " pixels)" << G4endl;
}

void RunAction::GenerateScreenHeatmapFromCSV(const G4String& csvFile, const G4String& outImage) const
{
  const std::string scriptName = "plot_screen_heatmap.py";
  {
    std::ofstream py(scriptName, std::ios::trunc);
    if (!py) {
      G4cerr << "[RunAction] Failed to create " << scriptName << G4endl;
      return;
    }
    py << R"PY(#!/usr/bin/env python3
import csv
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def main():
    csv_path = sys.argv[1] if len(sys.argv) > 1 else "screen_pixels.csv"
    out_path = sys.argv[2] if len(sys.argv) > 2 else "screen_pixels_heatmap.png"

    data = {}
    max_iy, max_iz = -1, -1
    with open(csv_path, newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            iy = int(row["iy"])
            iz = int(row["iz"])
            e = float(row["edep_MeV"])
            data[(iy, iz)] = e
            max_iy = max(max_iy, iy)
            max_iz = max(max_iz, iz)

    if max_iy < 0 or max_iz < 0:
        raise RuntimeError("No pixel data in CSV")

    grid = [[0.0] * (max_iz + 1) for _ in range(max_iy + 1)]
    for (iy, iz), e in data.items():
        grid[iy][iz] = e

    fig, ax = plt.subplots(figsize=(7, 6), dpi=150)
    im = ax.imshow(grid, origin="lower", aspect="auto", cmap="inferno")
    ax.set_xlabel("iz")
    ax.set_ylabel("iy")
    ax.set_title("Screen pixel energy (MeV)")
    cbar = fig.colorbar(im, ax=ax)
    cbar.set_label("MeV")
    fig.tight_layout()
    fig.savefig(out_path)
    print(f"[heatmap] saved {out_path}")


if __name__ == "__main__":
    main()
)PY";
  }

  const std::string csv = std::string(csvFile);
  const std::string out = std::string(outImage);
  const std::string cmdPy3 = "python3 " + scriptName + " " + csv + " " + out;
  int rc = std::system(cmdPy3.c_str());
  if (rc != 0) {
    const std::string cmdPy = "python " + scriptName + " " + csv + " " + out;
    rc = std::system(cmdPy.c_str());
  }

  if (rc == 0) {
    G4cout << "[RunAction] Heatmap saved: " << outImage << G4endl;
  } else {
    G4cerr << "[RunAction] Failed to generate heatmap from " << csvFile
           << " (python/matplotlib unavailable?)" << G4endl;
  }
}

void RunAction::WriteProcessCSV_From(const std::map<G4String,G4long>& m, const G4String& file) const
{
  std::ofstream f(file);
  f << "process,count\n";
  for (const auto& kv : m) f << kv.first << "," << kv.second << "\n";
  f.close();
  G4cout << "[RunAction] Wrote " << file << " (" << m.size() << " processes)" << G4endl;
}

void RunAction::WriteRunSummaryCSV(G4double totalEdep, G4int nEvents, const G4String& file) const
{
  
  std::ofstream f(file);
  f << "total_edep_MeV,events,avg_per_neutron_MeV\n";
  f << std::setprecision(12)
    << (totalEdep/MeV) << "," << nEvents << ","
    << (nEvents>0 ? (totalEdep/nEvents)/MeV : 0.0) << "\n";
  f.close();
  G4cout << "[RunAction] Wrote " << file << G4endl;
}
