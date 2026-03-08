
#include <QtWidgets>
#include <QtMath>
#include <QProcess>
#include <QDir>
#include <QSplitter>
#include <QFormLayout>
#include <QTextEdit>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QTabWidget>
#include <QMenuBar>
#include <QLineEdit>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

static QString formatParam(double v)
{
    QString s = QString::number(v, 'f', 1);
    return s.replace('.', 'p');
}

// ======================= GeometryWidget =======================
class GeometryWidget : public QWidget {
public:
    GeometryWidget(QWidget* p=nullptr) : QWidget(p) { setMinimumHeight(220); }

    void setParams(double width_cm,
                   double length_cm,
                   double sample_to_screen_cm,
                   double source_to_sample_cm,
                   double alpha_deg)
    {
        w_ = width_cm;
        l_ = length_cm;
        samp2scr_ = sample_to_screen_cm;
        src2samp_ = source_to_sample_cm;
        alpha_deg_ = alpha_deg;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), Qt::white);
        p.setRenderHint(QPainter::Antialiasing, true);

        const double hx = w_ * 0.5; // X
        const double hy = l_ * 0.5; // Y

        const double y_source = 0.0;
        const double y_sample_c   = -src2samp_;
        const double y_sample_top = y_sample_c + hy;
        const double y_sample_bot = y_sample_c - hy;
        const double y_screen     = -(src2samp_ + samp2scr_);

        const double alpha_rad_half = qDegreesToRadians(std::abs(alpha_deg_) * 0.5);
        const double screen_half = (src2samp_ + samp2scr_) * std::tan(alpha_rad_half) * 1.05;

        double xmin = -std::max(hx, screen_half);
        double xmax =  std::max(hx, screen_half);
        double ymax = std::max(y_source, y_sample_top);
        double ymin = std::min(y_screen,  y_sample_bot);

        const double baseSpan = std::max(xmax - xmin, ymax - ymin);
        const double m = std::max(0.5, 0.05 * baseSpan);
        xmin -= m; xmax += m; ymin -= m; ymax += m;

        if (qFuzzyCompare(xmax, xmin)) xmax = xmin + 1.0;
        if (qFuzzyCompare(ymax, ymin)) ymax = ymin + 1.0;

        const double worldW = xmax - xmin;
        const double worldH = ymax - ymin;

        const double Sx = width()  / worldW;
        const double Sy = height() / worldH;
        const double S  = std::max(0.0001, std::min(Sx, Sy));

        const double contentW = worldW * S;
        const double contentH = worldH * S;
        const double left  = (width()  - contentW) * 0.5;
        const double top   = (height() - contentH) * 0.5;

        auto mapX = [&](double x){ return left + (x - xmin) * S; };
        auto mapY = [&](double y){ return top  + (ymax - y) * S; };

        
        QRectF sample(mapX(-hx), mapY(y_sample_c + hy),
                      mapX( hx) - mapX(-hx),
                      mapY(y_sample_c - hy) - mapY(y_sample_c + hy));
        p.setPen(QPen(QColor(0x1f,0x77,0xb4), 2));
        p.setBrush(QColor(0xcf,0xe8,0xff, 160));
        p.drawRect(sample);

        
        p.setPen(QPen(Qt::gray, 1, Qt::DashLine));
        p.drawLine(QPointF(mapX(0), mapY(ymin)), QPointF(mapX(0), mapY(ymax)));
        p.drawLine(QPointF(mapX(xmin), mapY(0)), QPointF(mapX(xmax), mapY(0)));

        
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::red);
        const QPointF Psrc(mapX(0), mapY(y_source));
        p.drawEllipse(Psrc, 4, 4);

        
        p.setPen(QPen(Qt::black, 3));
        const QPointF A(mapX(-screen_half), mapY(y_screen));
        const QPointF B(mapX( screen_half), mapY(y_screen));
        p.drawLine(A, B);

        
        QPen rayPen(QColor(220, 0, 0), 1, Qt::DashLine);
        rayPen.setCapStyle(Qt::FlatCap);
        p.setPen(rayPen);
        p.drawLine(Psrc, A);
        p.drawLine(Psrc, B);
    }

private:
    double w_ = 5.0;
    double l_ = 10.0;
    double samp2scr_ = 3.0;
    double src2samp_ = 20.0;
    double alpha_deg_ = 0.0;
};

// ======================= MainWindow =======================
class MainWindow : public QMainWindow {
public:
    MainWindow() {
        setWindowTitle("Neutron Beam – Qt GUI");
        resize(1100, 700);

        auto leftCol = new QWidget;
        auto leftLay = new QVBoxLayout(leftCol);

        auto tabs = new QTabWidget;

        // Geometry
        auto tabGeom = new QWidget;
        auto formGeom = new QFormLayout(tabGeom);
        sbGeomWidth_  = mkSpin(0.0, 200.0, 3.0, "cm");
        sbGeomHeight_ = mkSpin(0.0, 200.0, 3.0, "cm");
        sbGeomLength_ = mkSpin(0.0, 200.0, 4.0, "cm");
        formGeom->addRow("Width:",  sbGeomWidth_);
        formGeom->addRow("Height:", sbGeomHeight_);
        formGeom->addRow("Length:", sbGeomLength_);

        // --- NEW: Material
        auto tabMat  = new QWidget;
        auto formMat = new QFormLayout(tabMat);
        for (int i = 0; i < 3; ++i) {
            edMatFormula_[i] = new QLineEdit;
            edMatFormula_[i]->setPlaceholderText("e.g. NaCl, H2SO4 or G4_WATER");

            sbMatMass_[i] = new QDoubleSpinBox;
            sbMatMass_[i]->setRange(0.0, 100.0);
            sbMatMass_[i]->setDecimals(3);
            sbMatMass_[i]->setSuffix(" %");
            sbMatMass_[i]->setSingleStep(1.0);
            sbMatMass_[i]->setValue(i == 0 ? 100.0 : 0.0); 

            auto row = new QWidget;
            auto hb  = new QHBoxLayout(row);
            hb->setContentsMargins(0,0,0,0);
            hb->addWidget(edMatFormula_[i], 1);
            hb->addSpacing(8);
            hb->addWidget(sbMatMass_[i], 0);
            formMat->addRow(QString("Component %1:").arg(i+1), row);
        }
        sbMatRho_ = new QDoubleSpinBox;
        sbMatRho_->setRange(0.001, 100.0);
        sbMatRho_->setDecimals(4);
        sbMatRho_->setSingleStep(0.01);
        sbMatRho_->setValue(2.33);
        sbMatRho_->setSuffix(" g/cm3");
        formMat->addRow("Density:", sbMatRho_);

        // Scene
        auto tabScene = new QWidget;
        auto formScene = new QFormLayout(tabScene);
        sbSourceToSample_ = mkSpin(0.0, 500.0, 15.0, "cm");
        sbSampleToScreen_ = mkSpin(0.0, 500.0,  3.0, "cm");
        formScene->addRow("Source→Sample:", sbSourceToSample_);
        formScene->addRow("Sample→Screen:", sbSampleToScreen_);

        // Beam
        auto tabBeam = new QWidget;
        auto formBeam = new QFormLayout(tabBeam);
        sbBeamAlpha_   = mkSpin(-90.0, 90.0, 15.5, "deg");
        sbBeamAlpha_->setSingleStep(0.5);
        sbBeamEnergy_  = mkSpin(0.0, 1000.0, 2.45, "MeV");
        sbBeamNEvents_ = mkIntSpin(1, 1000000000, 100); // N events (>=1)
        cbHepRep_      = new QCheckBox("HepRep");
        cbHepRep_->setToolTip("Сохранить HepRep-файл с треками/хитами во время Run");
        auto hb = new QHBoxLayout; 
        auto wLine = new QWidget;  wLine->setLayout(hb);
        hb->setContentsMargins(0,0,0,0);
        hb->addWidget(new QLabel("Events (N):"));
        hb->addWidget(sbBeamNEvents_, 1);
        hb->addSpacing(12);
        hb->addWidget(cbHepRep_);
        formBeam->addRow("Alpha:",  sbBeamAlpha_);
        formBeam->addRow("Energy:", sbBeamEnergy_);
        formBeam->addRow(wLine);

        
        tabs->addTab(tabGeom,  "Geometry");
        tabs->addTab(tabMat,   "Material");   // <--- NEW
        tabs->addTab(tabScene, "Scene");
        tabs->addTab(tabBeam,  "Beam");

        
        auto visBtn   = new QPushButton("Vis3D");
        auto testBtn  = new QPushButton("Test"); 
        auto runBtn   = new QPushButton("Run");  // batch
        text_ = new QTextEdit; text_->setReadOnly(true); text_->setMinimumHeight(160);

        auto btnRow = new QWidget;
        auto btnLay = new QHBoxLayout(btnRow);
        btnLay->setContentsMargins(0,0,0,0);
        btnLay->addWidget(visBtn);
        btnLay->addWidget(testBtn); 
        btnLay->addWidget(runBtn);
        btnLay->addStretch(1);

        leftLay->addWidget(tabs);
        leftLay->addWidget(btnRow);
        leftLay->addSpacing(8);
        leftLay->addWidget(new QLabel("Explanation / Log"));
        leftLay->addWidget(text_, 1);
        leftCol->setMinimumWidth(360);
        leftCol->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);

        
        view_ = new GeometryWidget;
        syncPreview();

        auto split = new QSplitter(Qt::Horizontal);
        split->addWidget(leftCol);
        split->addWidget(view_);
        split->setStretchFactor(0, 0);
        split->setStretchFactor(1, 1);
        setCentralWidget(split);

        auto upd = [this]{ syncPreview(); };
        auto connectSpin = [&](QDoubleSpinBox* sb){
            connect(sb, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                    this, [=](double){ Q_UNUSED(sb); upd(); });
        };
        connectSpin(sbGeomWidth_);
        connectSpin(sbGeomHeight_);
        connectSpin(sbGeomLength_);
        connectSpin(sbSourceToSample_);
        connectSpin(sbSampleToScreen_);
        connectSpin(sbBeamAlpha_);
        connectSpin(sbBeamEnergy_);
        

        connect(visBtn,  &QPushButton::clicked, this, [=]{ runVis3D(); });
        connect(testBtn, &QPushButton::clicked, this, [=]{ runInteractiveTest(); });
        connect(runBtn,  &QPushButton::clicked, this, [=]{ runBatchViaMacro(); });
    }

private:
    QDoubleSpinBox* mkSpin(double lo, double hi, double val, const QString& suffix) {
        auto sb = new QDoubleSpinBox;
        sb->setRange(lo, hi);
        sb->setDecimals(5);
        sb->setValue(val);
        sb->setSuffix(" " + suffix);
        const double step = std::max((hi - lo) / 200.0, 0.000001);
        sb->setSingleStep(step);
        return sb;
    }
    QSpinBox* mkIntSpin(int lo, int hi, int val) {
        auto sb = new QSpinBox;
        sb->setRange(lo, hi);
        sb->setValue(val);
        sb->setSingleStep(1);
        return sb;
    }

    void syncPreview() {
        view_->setParams(
            sbGeomWidth_->value(),
            sbGeomLength_->value(),
            sbSampleToScreen_->value(),
            sbSourceToSample_->value(),
            sbBeamAlpha_->value()
        );
    }

    QString findExe(QString* workDirOut=nullptr) const {
        QDir appDir = QCoreApplication::applicationDirPath();
        QString exe = appDir.absoluteFilePath("../build/SpectrumSim");
        QDir workDir = QDir::current();
        if (!QFileInfo::exists(exe))
            exe = appDir.absoluteFilePath("./SpectrumSim");
        if (workDirOut) *workDirOut = workDir.absolutePath();
        return exe;
    }

    QString makeRunDir_(const QString& baseDir) {
        if (!QDir().mkpath(baseDir)) return QString();
        const QString stamp = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss");
        QString runDir = QDir(baseDir).absoluteFilePath(stamp);
        int suffix = 1;
        while (QFileInfo::exists(runDir)) {
            runDir = QDir(baseDir).absoluteFilePath(stamp + QString("_%1").arg(suffix++));
        }
        if (!QDir().mkpath(runDir)) return QString();
        return runDir;
    }

    bool writeGuiSnapshot_(const QString& runDir,
                           const QString& mode,
                           const QString& exe,
                           const QStringList& args,
                           const QString& macroPath,
                           const QProcessEnvironment& env,
                           double W, double H, double L,
                           double S1, double S2, double A, double E,
                           quint64 N, bool makeHepRep) {
        QJsonObject root;
        root.insert("created_at_iso", QDateTime::currentDateTime().toString(Qt::ISODate));
        root.insert("mode", mode);
        root.insert("executable", exe);
        root.insert("working_directory", runDir);
        root.insert("macro_path", macroPath);

        QJsonArray argsJson;
        for (const auto& a : args) argsJson.append(a);
        root.insert("arguments", argsJson);

        QJsonObject gui;
        gui.insert("width_cm", W);
        gui.insert("height_cm", H);
        gui.insert("length_cm", L);
        gui.insert("source_to_sample_cm", S1);
        gui.insert("sample_to_screen_cm", S2);
        gui.insert("alpha_deg", A);
        gui.insert("energy_MeV", E);
        gui.insert("events", static_cast<qint64>(N));
        gui.insert("heprep_enabled", makeHepRep);
        gui.insert("density_g_cm3", sbMatRho_ ? sbMatRho_->value() : 0.0);

        QJsonArray mats;
        for (int i = 0; i < 3; ++i) {
            QJsonObject m;
            m.insert("component", i + 1);
            m.insert("formula", edMatFormula_[i] ? edMatFormula_[i]->text().trimmed() : QString());
            m.insert("mass_percent", sbMatMass_[i] ? sbMatMass_[i]->value() : 0.0);
            mats.append(m);
        }
        gui.insert("materials", mats);
        root.insert("gui", gui);

        QJsonObject envJson;
        const QStringList tracked = {
            "G4FORCENUMBEROFTHREADS",
            "G4SAMPLE_W_CM",
            "G4SAMPLE_H_CM",
            "G4SAMPLE_L_CM",
            "G4SRC_TO_SAMP_CM",
            "G4SAMP_TO_SCR_CM",
            "G4BEAM_ALPHA_DEG",
            "G4INTERACTIVE_MACRO",
            "G4VIS_DEFAULT_DRIVER",
            "G4VIS3D_ONLY",
            "G4OUT_ROOT",
            "G4SAMPLE_MAT1_FORMULA",
            "G4SAMPLE_MAT1_W",
            "G4SAMPLE_MAT2_FORMULA",
            "G4SAMPLE_MAT2_W",
            "G4SAMPLE_MAT3_FORMULA",
            "G4SAMPLE_MAT3_W",
            "G4SAMPLE_RHO_G_CM3"
        };
        for (const auto& key : tracked) {
            if (env.contains(key)) envJson.insert(key, env.value(key));
        }
        root.insert("environment", envJson);

        const QString snapPath = QDir(runDir).absoluteFilePath("gui_input_snapshot.json");
        QSaveFile f(snapPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
        const auto blob = QJsonDocument(root).toJson(QJsonDocument::Indented);
        if (f.write(blob) != blob.size()) return false;
        return f.commit();
    }

    
    void pushMaterialEnv_(QProcessEnvironment& env) {
        auto put = [&](int idx){
            const QString fkey = QString("G4SAMPLE_MAT%1_FORMULA").arg(idx+1);
            const QString wkey = QString("G4SAMPLE_MAT%1_W").arg(idx+1);

            QString formula = edMatFormula_[idx] ? edMatFormula_[idx]->text().trimmed() : QString();
            double  wfrac   = sbMatMass_[idx]    ? (sbMatMass_[idx]->value() / 100.0) : 0.0;

            if (!formula.isEmpty() && wfrac > 0.0) {
                env.insert(fkey, formula);
                env.insert(wkey, QString::number(wfrac, 'f', 6));
            } else {
                env.remove(fkey);
                env.remove(wkey);
            }
        };
        for (int i = 0; i < 3; ++i) put(i);
        if (sbMatRho_ && sbMatRho_->value() > 0.0) {
            env.insert("G4SAMPLE_RHO_G_CM3", QString::number(sbMatRho_->value(), 'f', 6));
        } else {
            env.remove("G4SAMPLE_RHO_G_CM3");
        }
    }

    
    void runVis3D() {
        QString workDir;
        QString exe = findExe(&workDir);
        if (!QFileInfo::exists(exe)) {
            statusBar()->showMessage("SpectrumSim not found");
            if (text_) text_->append("[ERR] SpectrumSim not found");
            return;
        }

        const double W   = sbGeomWidth_->value();
        const double H   = sbGeomHeight_->value();
        const double L   = sbGeomLength_->value();
        const double S1  = sbSourceToSample_->value();
        const double S2  = sbSampleToScreen_->value();
        const double A   = sbBeamAlpha_->value();
        const double E   = sbBeamEnergy_->value();

        auto num2 = [](double v){ return QString::number(v, 'f', 3); };

        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert("G4SAMPLE_W_CM",         num2(W));
        env.insert("G4SAMPLE_H_CM",         num2(H));
        env.insert("G4SAMPLE_L_CM",         num2(L));
        env.insert("G4SRC_TO_SAMP_CM",      num2(S1));
        env.insert("G4SAMP_TO_SCR_CM",      num2(S2));
        env.insert("G4BEAM_ALPHA_DEG",      num2(A)); 
        env.insert("G4VIS3D_ONLY",          "1");     
        env.remove("G4INTERACTIVE_MACRO");           

        
        pushMaterialEnv_(env);

        launch(exe, workDir, env, /*args*/{});
        if (text_) {
            text_->append(QString("[VIS3D] %1\n[DIR] %2")
                          .arg(exe, workDir));
            text_->append(QString("Vis3D: W=%1 cm, H=%2 cm, L=%3 cm, Src→Samp=%4 cm, Samp→Scr=%5 cm, α=%6 deg, E=%7 MeV")
                          .arg(W,0,'f',2).arg(H,0,'f',2).arg(L,0,'f',2)
                          .arg(S1,0,'f',2).arg(S2,0,'f',2).arg(A,0,'f',2).arg(E,0,'f',2));
            text_->append("[VIS3D] Geometry+Material sent. Opening viewer (no BeamOn) …");
        }
    }

    
    void runInteractiveTest() {
        QString baseWorkDir;
        QString exe = findExe(&baseWorkDir);
        if (!QFileInfo::exists(exe)) {
            statusBar()->showMessage("SpectrumSim not found");
            if (text_) text_->append("[ERR] SpectrumSim not found");
            return;
        }

        const QString workDir = makeRunDir_(baseWorkDir);
        if (workDir.isEmpty()) {
            statusBar()->showMessage("Cannot create run directory");
            if (text_) text_->append(QString("[ERR] Cannot create run directory in %1").arg(baseWorkDir));
            return;
        }

        
        const double W   = sbGeomWidth_->value();
        const double H   = sbGeomHeight_->value();
        const double L   = sbGeomLength_->value();
        const double S1  = sbSourceToSample_->value();
        const double S2  = sbSampleToScreen_->value();
        const double A   = sbBeamAlpha_->value();
        const double E   = sbBeamEnergy_->value();
        const quint64 N  = static_cast<quint64>(sbBeamNEvents_->value());
        const bool makeHepRep = cbHepRep_->isChecked();

        
        QDir dir(workDir);
        const QString macPath = dir.absoluteFilePath("test.mac");
        QFile f(macPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            if (text_) text_->append(QString("[ERR] Cannot write macro: %1").arg(macPath));
            return;
        }

        const QString baseName = QString("events_W%1_H%2_L%3_A%4_E%5_N%6")
                                     .arg(W,0,'f',1).arg(H,0,'f',1).arg(L,0,'f',1)
                                     .arg(A,0,'f',1).arg(E,0,'f',3).arg(QString::number(N));

        QTextStream ts(&f);
        ts << "# Auto-generated TEST macro (interactive)\n";
        ts << "/control/verbose 1\n";
        ts << "/run/verbose 1\n";
        ts << "/event/verbose 0\n";
        ts << "/tracking/verbose 0\n";

        
        ts << "/src/energy " << QString::number(E, 'f', 6) << " MeV\n";
        ts << "/src/alpha "  << QString::number(A, 'f', 6) << " deg\n";

        // --- Visualization (OGL Qt) ---
        ts << "\n# --- Visualization (OGL) ---\n";
        ts << "/vis/initialize\n";
        ts << "/vis/open OGL 1100x800-40+40\n"; // OGL == OpenGLStoredQt
        ts << "/vis/drawVolume\n";
        ts << "/vis/scene/add/axes 0 0 0 10 cm\n";
        ts << "/tracking/storeTrajectory 1\n";
        ts << "/vis/scene/add/trajectories smooth\n";
        ts << "/vis/scene/add/hits\n";
        ts << "/vis/scene/endOfEventAction accumulate\n";
        ts << "/vis/viewer/set/style surface\n";
        ts << "/vis/viewer/set/autoRefresh true\n";

        if (makeHepRep) {
            ts << "\n# HepRep dump (parallel file output)\n";
            ts << "/vis/open HepRepFile " << dir.absoluteFilePath(baseName) << "\n";
        }

        // --- Run ---
        ts << "\n# --- Run ---\n";
        ts << "/vis/viewer/refresh\n";
        ts << "/run/beamOn " << QString::number(N) << "\n";

        if (makeHepRep) {
            ts << "/vis/flush\n"; 
        }
        f.close();

        
        auto num6 = [](double v){ return QString::number(v, 'f', 6); };
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert("G4FORCENUMBEROFTHREADS", "7");
        env.insert("G4SAMPLE_W_CM",         num6(W));
        env.insert("G4SAMPLE_H_CM",         num6(H));
        env.insert("G4SAMPLE_L_CM",         num6(L));
        env.insert("G4SRC_TO_SAMP_CM",      num6(S1));
        env.insert("G4SAMP_TO_SCR_CM",      num6(S2));
        env.insert("G4BEAM_ALPHA_DEG",      num6(A));
        env.remove("G4VIS3D_ONLY");
        env.insert("G4INTERACTIVE_MACRO",   "1");                
        env.insert("G4VIS_DEFAULT_DRIVER",  "OGL");              

        const QString outName = QString("spectrum_W%1_H%2_L%3_A%4_E%5_N%6.root")
                                    .arg(W,0,'f',1).arg(H,0,'f',1).arg(L,0,'f',1)
                                    .arg(A,0,'f',1).arg(E,0,'f',3).arg(QString::number(N));
        env.insert("G4OUT_ROOT",            dir.absoluteFilePath(outName));

        
        pushMaterialEnv_(env);

        const QStringList args{ macPath };
        if (!writeGuiSnapshot_(workDir, "interactive_test", exe, args, macPath, env,
                               W, H, L, S1, S2, A, E, N, makeHepRep)) {
            if (text_) text_->append("[WARN] Failed to write gui_input_snapshot.json");
        }

        launch(exe, workDir, env, args);

        if (text_) {
            text_->append(QString("[TEST] %1").arg(exe));
            text_->append(QString("[DIR] %1").arg(workDir));
            text_->append(QString("[MAC] %1").arg(macPath));
            text_->append(QString("Test: /src/energy=%1 MeV, /src/alpha=%2 deg, /run/beamOn %3")
                          .arg(E,0,'f',3).arg(A,0,'f',3).arg(QString::number(N)));
            if (makeHepRep) {
                const QString hep = dir.absoluteFilePath(baseName + ".heprep");
                text_->append(QString("[HepRep] enabled → %1").arg(hep));
            }
            text_->append("[TEST] Interactive session started (with visualization)");
        }
    }

    
    void runBatchViaMacro() {
        QString baseWorkDir;
        QString exe = findExe(&baseWorkDir);
        if (!QFileInfo::exists(exe)) {
            statusBar()->showMessage("SpectrumSim not found");
            if (text_) text_->append("[ERR] SpectrumSim not found");
            return;
        }

        const QString workDir = makeRunDir_(baseWorkDir);
        if (workDir.isEmpty()) {
            statusBar()->showMessage("Cannot create run directory");
            if (text_) text_->append(QString("[ERR] Cannot create run directory in %1").arg(baseWorkDir));
            return;
        }

        
        const double W   = sbGeomWidth_->value();
        const double H   = sbGeomHeight_->value();
        const double L   = sbGeomLength_->value();
        const double S1  = sbSourceToSample_->value();
        const double S2  = sbSampleToScreen_->value();
        const double A   = sbBeamAlpha_->value();
        const double E   = sbBeamEnergy_->value();
        const quint64 N  = static_cast<quint64>(sbBeamNEvents_->value());
        const bool makeHepRep = cbHepRep_->isChecked();

        
        QDir dir(workDir);
        const QString macPath = dir.absoluteFilePath("run.mac");
        QFile f(macPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            if (text_) text_->append(QString("[ERR] Cannot write macro: %1").arg(macPath));
            return;
        }

        const QString hepBase = dir.absoluteFilePath(
            QString("events_W%1_H%2_L%3_A%4_E%5_N%6")
                .arg(W,0,'f',1).arg(H,0,'f',1).arg(L,0,'f',1)
                .arg(A,0,'f',1).arg(E,0,'f',3).arg(QString::number(N))
        );

        QTextStream ts(&f);
        ts << "# Auto-generated by Qt GUI — do not edit by hand\n";
        ts << "/control/verbose 1\n";
        ts << "/run/verbose 1\n";
        ts << "/event/verbose 0\n";
        ts << "/tracking/verbose 0\n";

        ts << "/src/energy " << QString::number(E, 'f', 6) << " MeV\n";
        ts << "/src/alpha "  << QString::number(A, 'f', 6) << " deg\n";

        if (makeHepRep) {
            ts << "\n# --- HepRep only (batch) ---\n";
            ts << "/vis/initialize\n";
            ts << "/vis/open HepRepFile " << hepBase << "\n";
            ts << "/tracking/storeTrajectory 1\n";
            ts << "/vis/drawVolume\n";
            ts << "/vis/scene/add/trajectories smooth\n";
            ts << "/vis/scene/add/hits\n";
            ts << "/vis/scene/endOfEventAction accumulate\n";
            ts << "# --- End HepRep ---\n\n";
        }

        ts << "/run/beamOn " << QString::number(N) << "\n";
        if (makeHepRep) {
            ts << "/vis/flush\n";
        }
        f.close();

        auto num6 = [](double v){ return QString::number(v, 'f', 6); };
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert("G4FORCENUMBEROFTHREADS", "7");
        env.insert("G4SAMPLE_W_CM",         num6(W));
        env.insert("G4SAMPLE_H_CM",         num6(H));
        env.insert("G4SAMPLE_L_CM",         num6(L));
        env.insert("G4SRC_TO_SAMP_CM",      num6(S1));
        env.insert("G4SAMP_TO_SCR_CM",      num6(S2));
        env.insert("G4BEAM_ALPHA_DEG",      num6(A));
        env.remove("G4VIS3D_ONLY");
        env.remove("G4INTERACTIVE_MACRO");

        const QString outName = QString("spectrum_W%1_H%2_L%3_A%4_E%5_N%6.root")
                                    .arg(W,0,'f',1).arg(H,0,'f',1).arg(L,0,'f',1)
                                    .arg(A,0,'f',1).arg(E,0,'f',3).arg(QString::number(N));
        env.insert("G4OUT_ROOT",            dir.absoluteFilePath(outName));

        
        pushMaterialEnv_(env);

        const QStringList args{ macPath };
        if (!writeGuiSnapshot_(workDir, "batch_run", exe, args, macPath, env,
                               W, H, L, S1, S2, A, E, N, makeHepRep)) {
            if (text_) text_->append("[WARN] Failed to write gui_input_snapshot.json");
        }

        launch(exe, workDir, env, args);

        if (text_) {
            text_->append(QString("[RUN] %1").arg(exe));
            text_->append(QString("[DIR] %1").arg(workDir));
            text_->append(QString("[MAC] %1").arg(macPath));
            text_->append(QString("Macro set: /src/energy=%1 MeV, /src/alpha=%2 deg, /run/beamOn %3")
                          .arg(E,0,'f',3).arg(A,0,'f',3).arg(QString::number(N)));
            if (makeHepRep) text_->append(QString("[HepRep] enabled → %1.heprep").arg(hepBase));
            text_->append("[RUN] Batch started (no visualization)");
        }
    }

    void launch(const QString& exe, const QString& workDir, const QProcessEnvironment& env, const QStringList& args)
    {
        if (proc_) { proc_->kill(); proc_->deleteLater(); proc_ = nullptr; }
        proc_ = new QProcess(this);
        proc_->setProgram(exe);
        proc_->setWorkingDirectory(workDir);
        proc_->setProcessEnvironment(env);
        proc_->setProcessChannelMode(QProcess::MergedChannels);
        proc_->setArguments(args);

        connect(proc_, &QProcess::readyReadStandardOutput, this, [this]{
            if (!proc_) return;
            const QByteArray data = proc_->readAllStandardOutput();
            if (text_) text_->append(QString::fromLocal8Bit(data));
        });
        connect(proc_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e){
            if (text_) text_->append(QString("[ERR] QProcess error: %1").arg(int(e)));
        });
        connect(proc_, QOverload<int,QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this](int code, QProcess::ExitStatus st){
            if (text_) text_->append(
                QString("[EXIT] code=%1, status=%2").arg(code).arg(st==QProcess::NormalExit?"Normal":"Crashed"));
            statusBar()->showMessage("SpectrumSim finished");
        });

        statusBar()->showMessage("Launching …");
        proc_->start();
    }

private:
    GeometryWidget* view_ = nullptr;
    QTextEdit* text_ = nullptr;

    QDoubleSpinBox *sbGeomWidth_ = nullptr, *sbGeomHeight_ = nullptr, *sbGeomLength_ = nullptr;
    QDoubleSpinBox *sbSourceToSample_ = nullptr, *sbSampleToScreen_ = nullptr;
    QDoubleSpinBox *sbBeamAlpha_ = nullptr, *sbBeamEnergy_ = nullptr;
    QSpinBox      *sbBeamNEvents_ = nullptr;
    QCheckBox     *cbHepRep_ = nullptr;

    // --- NEW: Material tab controls ---
    QLineEdit*      edMatFormula_[3] = {nullptr, nullptr, nullptr};
    QDoubleSpinBox* sbMatMass_[3]    = {nullptr, nullptr, nullptr};
    QDoubleSpinBox* sbMatRho_        = nullptr;

    QProcess* proc_ = nullptr;
};

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    MainWindow w;
    w.show();
    return app.exec();
}
