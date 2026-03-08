#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

// Geant4 core
#include "G4RunManagerFactory.hh"
#include "G4UImanager.hh"
#include "G4UIExecutive.hh"

// Visualization
#include "G4VisExecutive.hh"

// Physics
#include "G4PhysListFactory.hh"
#include "G4VModularPhysicsList.hh"

// Your project headers
#include "DetectorConstruction.hh"
#include "ActionInitialization.hh"


#ifdef G4UI_USE_QT
  #include "G4UIQt.hh"
  #include <QDockWidget>
  #include <QTimer>
  #include <QWidget>
  #include <QMainWindow>
#endif


static void OpenViewerAndDraw(G4UImanager* ui)
{
    ui->ApplyCommand("/control/verbose 0");
    ui->ApplyCommand("/run/verbose 0");
    ui->ApplyCommand("/event/verbose 0");
    ui->ApplyCommand("/tracking/verbose 0");

    
    if (ui->ApplyCommand("/vis/open OGL 1100x800-40+40") != 0) {
        ui->ApplyCommand("/vis/open OGLSQt 1100x800-40+40");
    }

    ui->ApplyCommand("/vis/drawVolume");
    ui->ApplyCommand("/vis/scene/add/axes 0 0 0 10 cm");
    ui->ApplyCommand("/vis/viewer/set/style surface");
    ui->ApplyCommand("/vis/viewer/set/autoRefresh true");
    ui->ApplyCommand("/vis/viewer/refresh");
}


static void HideQtSideAndBottom(G4UIExecutive* uiExec)
{
#ifdef G4UI_USE_QT
    if (!uiExec) return;
    if (auto* session = uiExec->GetSession()) {
        if (auto* uiqt = dynamic_cast<G4UIQt*>(session)) {
            QTimer::singleShot(0, [uiqt]() {
                if (auto* w = uiqt->GetCoutDockWidget()) { w->hide(); }
                if (auto* uiw = uiqt->GetUserInterfaceWidget()) {
                    if (auto* d = qobject_cast<QDockWidget*>(uiw->parentWidget())) d->hide();
                    else uiw->hide();
                }
                if (auto* w = uiqt->GetSceneTreeWidget()) {
                    if (auto* d = qobject_cast<QDockWidget*>(w->parentWidget())) d->hide();
                    else w->hide();
                }
                if (auto* w = uiqt->GetViewerPropertiesWidget()) {
                    if (auto* d = qobject_cast<QDockWidget*>(w->parentWidget())) d->hide();
                    else w->hide();
                }
                if (auto* w = uiqt->GetPickInfosWidget()) {
                    if (auto* d = qobject_cast<QDockWidget*>(w->parentWidget())) d->hide();
                    else w->hide();
                }
                
            });
        }
    }
#else
    (void)uiExec;
#endif
}

int main(int argc, char** argv)
{
    
    std::string macro;
    if (argc > 1 && argv[1] && argv[1][0] != '\0') {
        macro = argv[1];
    }

    
    const bool vis3dOnly = []{
        const char* v = std::getenv("G4VIS3D_ONLY");
        return v && std::string(v) == "1";
    }();

    
    const bool interactiveMacro = []{
        const char* v = std::getenv("G4INTERACTIVE_MACRO");
        return v && std::string(v) == "1";
    }();

    if (vis3dOnly) {
        std::cout << "[VIS3D] Visualization-only mode (G4VIS3D_ONLY=1)\n";
    }
    if (interactiveMacro && !macro.empty()) {
        std::cout << "[TEST] Interactive+Macro mode (G4INTERACTIVE_MACRO=1)\n";
    }

    // ---- RunManager ----
    auto* runManager =
        G4RunManagerFactory::CreateRunManager(G4RunManagerType::Default);

    
    runManager->SetUserInitialization(new DetectorConstruction());

    
    G4PhysListFactory physFactory;
    G4VModularPhysicsList* phys = physFactory.GetReferencePhysList("FTFP_BERT_HP");
    runManager->SetUserInitialization(phys);

    
    runManager->SetUserInitialization(new ActionInitialization());

    
    runManager->Initialize();

    // UI manager
    G4UImanager* UImanager = G4UImanager::GetUIpointer();

    
    if (!macro.empty() && !vis3dOnly && !interactiveMacro) {
        
        auto visForBatch = std::make_unique<G4VisExecutive>();
        visForBatch->Initialize();

        const auto rc = UImanager->ApplyCommand(G4String("/control/execute ") + macro.c_str());
        if (rc != 0) {
            std::cerr << "[ERR] Failed to execute macro: " << macro << " (rc=" << rc << ")\n";
        }
        delete runManager;
        return rc;
    }

    
    G4VisExecutive visManager;
    visManager.Initialize();

    
    auto ui = std::make_unique<G4UIExecutive>(argc, argv);

    
    HideQtSideAndBottom(ui.get());

    if (vis3dOnly) {
        
        OpenViewerAndDraw(UImanager);
    } else if (interactiveMacro && !macro.empty()) {
        
        int rc = UImanager->ApplyCommand(G4String("/control/execute ") + macro.c_str());
        if (rc != 0) {
            std::cerr << "[WARN] interactive macro failed (rc=" << rc << "). Using default viewer.\n";
            OpenViewerAndDraw(UImanager);
        }
    } else {
        
        bool visMacPresent = std::ifstream("vis.mac").good();
        if (visMacPresent) {
            int rc = UImanager->ApplyCommand("/control/execute vis.mac");
            if (rc != 0) {
                std::cerr << "[WARN] vis.mac failed (rc=" << rc << "), using default viewer.\n";
                OpenViewerAndDraw(UImanager);
            }
        } else {
            OpenViewerAndDraw(UImanager);
        }
    }

    
    ui->SessionStart();

    
    delete runManager;
    return 0;
}
