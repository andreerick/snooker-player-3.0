#include "SettingsDialog.h"
#include "SpeechAnnouncer.h"
#include "UiUtils.h"
#include "CameraMireDialog.h"
#include "LiveTableDialog.h"
#include "CameraSetup.h"
#include "TableDimensions.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QStandardItemModel>
#include <QPushButton>
#include <QLabel>
#include <QFrame>
#include <QMessageBox>
#include <QSettings>
#include <QCoreApplication>
#include <QFile>
#include <QScrollArea>
#include <QSpinBox>
#include <QProcess>
#include <opencv2/videoio.hpp>

namespace
{
    const QString kBg = "#000000";
    const QString kPanel = "#111316";
    const QString kBorder = "#2a2d31";
    const QString kGreen = "#1a9000";
    const QString kGray = "#7a7f87";
    const QString kWhite = "#f5f5f5";
    const QString kRed = "#e74c3c";

    QString settingsFilePath()
    {
        return QCoreApplication::applicationDirPath() + "/settings.ini";
    }

    void showInfo(QWidget* parent, const QString& title, const QString& text)
    {
        QMessageBox box(QMessageBox::Information, title, text, QMessageBox::Ok, parent);
        applyDarkTitleBar(&box);
        box.setStyleSheet(
            "QMessageBox { background-color: " + kBg + "; }"
            "QLabel { color: " + kWhite + "; background: transparent; }"
            "QPushButton { background-color: " + kPanel + "; color: " + kWhite + ";"
            "border: 1px solid " + kBorder + "; border-radius: 5px; padding: 6px 16px; }"
        );
        box.exec();
    }

    // Cree une cellule visuellement distincte (cadre + titre) pour un
    // groupe de reglages (Son / Camera / Logiciel) -- demande par
    // l'utilisateur ("des cellules bien distinctes"), plutot que la
    // simple liste de titres gris + widgets a plat de la version
    // precedente. Renvoie la disposition ou ajouter le contenu de la
    // cellule ; la cellule elle-meme est deja ajoutee a `parentLayout`.
    QVBoxLayout* addSettingsCard(QVBoxLayout* parentLayout, QWidget* parent, const QString& title)
    {
        QFrame* card = new QFrame(parent);
        card->setStyleSheet(
            "QFrame { background-color: " + kPanel + "; border: 1px solid " + kBorder + "; border-radius: 10px; }"
        );
        QVBoxLayout* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(16, 14, 16, 16);
        cardLayout->setSpacing(10);

        QLabel* titleLabel = new QLabel(title, card);
        titleLabel->setStyleSheet(
            "color: " + kGray + "; font-size: 11px; font-weight: bold; letter-spacing: 1px; background: transparent;"
        );
        cardLayout->addWidget(titleLabel);

        parentLayout->addWidget(card);
        return cardLayout;
    }

    // Ouvre brievement la camera `index` pour verifier sa presence, puis
    // la relache tout de suite (juste un test de detection, pas un
    // apercu) -- meme indices/backend par defaut que MainWindow (voir
    // toggleVisionTracking()), pour rester coherent avec ce que le suivi
    // camera reel essaiera d'ouvrir. Si le suivi camera tourne DEJA
    // (match en cours avec camera active), cette verification peut
    // renvoyer "non detectee" par erreur (le peripherique est deja
    // ouvert ailleurs) -- limitation connue, pas grave pour un simple
    // indicateur de statut consulte depuis les parametres.
    // Lance CalibrationTool.exe (executable separe, voir CMakeLists.txt)
    // sur la camera `index` en flux live -- meme dossier que
    // SnookerPlayer.exe puisque c'est une cible soeur du meme projet
    // CMake, generee au meme endroit.
    void launchCalibrationTool(QWidget* parent, int position, int cameraIndex)
    {
#ifdef Q_OS_WIN
        const QString toolName = "CalibrationTool.exe";
#else
        const QString toolName = "CalibrationTool";
#endif
        QString exePath = QCoreApplication::applicationDirPath() + "/" + toolName;
        if (!QFile::exists(exePath))
        {
            QMessageBox box(QMessageBox::Warning, "Utilitaire camera",
                toolName + " est introuvable a cote de l'executable principal.\n"
                "Recompilez le projet (cible CalibrationTool).", QMessageBox::Ok, parent);
            applyDarkTitleBar(&box);
            box.setStyleSheet(
                "QMessageBox { background-color: " + kBg + "; }"
                "QLabel { color: " + kWhite + "; background: transparent; }"
                "QPushButton { background-color: " + kPanel + "; color: " + kWhite + ";"
                "border: 1px solid " + kBorder + "; border-radius: 5px; padding: 6px 16px; }"
            );
            box.exec();
            return;
        }
        // 1er argument : la place au-dessus de la table (nom du fichier
        // camera_N.yml) ; 2e : l'index de la camera a ouvrir.
        QStringList args{ QString::number(position), QString::number(cameraIndex) };
        // Le fichier camera_N.yml est ecrit dans le dossier courant : celui
        // de l'application, ou l'assemblage des 3 cameras vient le lire.
        QProcess::startDetached(exePath, args, QCoreApplication::applicationDirPath());
    }
}

bool SettingsDialog::loadSpeechEnabled()
{
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    return settings.value("speech/enabled", true).toBool();
}

QString SettingsDialog::loadSpeechVoiceName()
{
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    return settings.value("speech/voiceName", QString()).toString();
}

QString SettingsDialog::loadRemoteVersion()
{
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    QString value = settings.value("ui/remoteVersion", "2.0").toString();
    return (value == "2.0") ? "2.0" : "1.0";
}

SettingsDialog::SettingsDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("Parametres");
    applyDarkTitleBar(this);
    resize(560, 720);
    setStyleSheet("background-color: " + kBg + "; color: " + kWhite + ";");

    QVBoxLayout* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    QScrollArea* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    QWidget* content = new QWidget(scrollArea);
    scrollArea->setWidget(content);
    outer->addWidget(scrollArea, 1);

    QVBoxLayout* layout = new QVBoxLayout(content);
    layout->setContentsMargins(24, 24, 24, 16);
    layout->setSpacing(14);

    QLabel* title = new QLabel("PARAMETRES", content);
    title->setStyleSheet("color: " + kWhite + "; font-size: 16px; font-weight: bold; letter-spacing: 1px;");
    layout->addWidget(title);

    const QString comboStyle =
        "QComboBox { background-color: " + kBg + "; color: " + kWhite + ";"
        "border: 1px solid " + kBorder + "; border-radius: 4px; padding: 6px; }";
    const QString smallButtonStyle =
        "QPushButton {"
        "  background-color: " + kBg + "; color: " + kWhite + ";"
        "  border: 1px solid " + kBorder + "; border-radius: 4px; padding: 6px 10px;"
        "}"
        "QPushButton:hover { border-color: " + kGray + "; }";

    // --- Son ---
    QVBoxLayout* soundCard = addSettingsCard(layout, content, "SON");

    m_speechCheckBox = new QCheckBox("Annonces vocales (points, fautes, changement de joueur)", content);
    m_speechCheckBox->setChecked(loadSpeechEnabled());
    m_speechCheckBox->setStyleSheet("color: " + kWhite + "; font-size: 13px; background: transparent;");
    connect(m_speechCheckBox, &QCheckBox::toggled, this, [this](bool checked)
        {
            QSettings settings(settingsFilePath(), QSettings::IniFormat);
            settings.setValue("speech/enabled", checked);
            settings.sync();
            emit speechEnabledChanged(checked);
        });
    soundCard->addWidget(m_speechCheckBox);

    // Choix de la voix : liste des voix francaises installees + "recommandee".
    // Moteur vocal local a la boite de dialogue (cet ecran existe avant
    // tout match, donc avant le SpeechAnnouncer de MainWindow).
    SpeechAnnouncer* voiceEngine = new SpeechAnnouncer(this);
    const QString recommended = voiceEngine->recommendedVoiceName();

    QWidget* voiceRow = new QWidget(content);
    QHBoxLayout* voiceRowLayout = new QHBoxLayout(voiceRow);
    voiceRowLayout->setContentsMargins(0, 0, 0, 0);
    QLabel* voiceLabel = new QLabel("Voix :", voiceRow);
    voiceLabel->setStyleSheet("color: " + kWhite + "; font-size: 13px; background: transparent;");
    m_voiceCombo = new QComboBox(voiceRow);
    m_voiceCombo->setStyleSheet(comboStyle);
    m_voiceCombo->addItem(recommended.isEmpty()
        ? QString("Voix recommandee (automatique)")
        : "Voix recommandee : " + SpeechAnnouncer::displayLabel(recommended), QString());
    for (const QVoice& voice : voiceEngine->availableVoices())
    {
        m_voiceCombo->addItem(SpeechAnnouncer::displayLabel(voice.name()), voice.name());
    }
    const int savedIndex = m_voiceCombo->findData(loadSpeechVoiceName());
    m_voiceCombo->setCurrentIndex(savedIndex >= 0 ? savedIndex : 0);

    QPushButton* listenButton = new QPushButton("Ecouter", voiceRow);
    listenButton->setStyleSheet(smallButtonStyle);

    auto selectedVoiceName = [this]() { return m_voiceCombo->currentData().toString(); };
    connect(m_voiceCombo, &QComboBox::currentIndexChanged, this, [this, selectedVoiceName](int)
        {
            const QString name = selectedVoiceName();
            QSettings settings(settingsFilePath(), QSettings::IniFormat);
            settings.setValue("speech/voiceName", name);
            settings.sync();
            emit speechVoiceChanged(name);
        });
    connect(listenButton, &QPushButton::clicked, this, [voiceEngine, selectedVoiceName]()
        {
            voiceEngine->setVoiceByName(selectedVoiceName());
            voiceEngine->preview("Alice, quatorze points. Au tour de Bob.");
        });
    voiceRowLayout->addWidget(voiceLabel);
    voiceRowLayout->addWidget(m_voiceCombo, 1);
    voiceRowLayout->addWidget(listenButton);
    soundCard->addWidget(voiceRow);

    QString voiceHintText =
        "Cliquez sur \"Ecouter\" pour entendre la voix choisie. Selon le moteur vocal installe sur "
        "cet ordinateur, les voix proposees different.";
#ifdef Q_OS_MACOS
    voiceHintText +=
        " Voix proposees : Amelie et Thomas (installees avec macOS).";
#endif
    QLabel* voiceHint = new QLabel(voiceHintText, content);
    voiceHint->setWordWrap(true);
    voiceHint->setStyleSheet("color: " + kGray + "; font-size: 10px; background: transparent;");
    soundCard->addWidget(voiceHint);

    // --- Telecommande ---
    QVBoxLayout* remoteCard = addSettingsCard(layout, content, "TELECOMMANDE");

    QWidget* remoteVersionRow = new QWidget(content);
    QHBoxLayout* remoteVersionRowLayout = new QHBoxLayout(remoteVersionRow);
    remoteVersionRowLayout->setContentsMargins(0, 0, 0, 0);
    QLabel* remoteVersionLabel = new QLabel("Modele :", remoteVersionRow);
    remoteVersionLabel->setStyleSheet("color: " + kWhite + "; font-size: 13px; background: transparent;");
    m_remoteVersionCombo = new QComboBox(remoteVersionRow);
    m_remoteVersionCombo->setStyleSheet(comboStyle);
    m_remoteVersionCombo->addItem("1 - Telecommande test (scenarios)", "1.0");
    m_remoteVersionCombo->addItem("2 - Telecommande simplifiee", "2.0");
    m_remoteVersionCombo->setCurrentIndex(loadRemoteVersion() == "2.0" ? 1 : 0);
    connect(m_remoteVersionCombo, &QComboBox::currentTextChanged, this, [this](const QString&)
        {
            QString value = m_remoteVersionCombo->currentData().toString();
            QSettings settings(settingsFilePath(), QSettings::IniFormat);
            settings.setValue("ui/remoteVersion", value);
            settings.sync();
            emit remoteVersionChanged(value);
        });
    remoteVersionRowLayout->addWidget(remoteVersionLabel);
    remoteVersionRowLayout->addWidget(m_remoteVersionCombo, 1);
    remoteCard->addWidget(remoteVersionRow);

    QLabel* remoteVersionHint = new QLabel(
        "La 1 garde tous les boutons de test (scenarios, rejeu, historique...). La 2 ne garde que "
        "les couleurs, Faute, Fin de break, Esc et Game -- pour jouer sans se perdre dans les "
        "options. Dans les deux cas, la telecommande se masque automatiquement des qu'un "
        "telephone se connecte (voir tuile Smartphone).",
        content
    );
    remoteVersionHint->setWordWrap(true);
    remoteVersionHint->setStyleSheet("color: " + kGray + "; font-size: 10px; background: transparent;");
    remoteCard->addWidget(remoteVersionHint);

    // --- Mode de suivi ---
    // "Manuel" : comptage a la telecommande, cameras uniquement pour le
    // guide de repositionnement. "Automatique" (suivi complet des billes
    // par camera) n'existe pas encore : liste mais non selectionnable.
    QVBoxLayout* trackingCard = addSettingsCard(layout, content, "MODE DE SUIVI");

    QComboBox* trackingCombo = new QComboBox(content);
    trackingCombo->setStyleSheet(comboStyle);
    trackingCombo->addItem("Manuel", "manual");
    trackingCombo->addItem("Automatique (bientot)", "auto");
    qobject_cast<QStandardItemModel*>(trackingCombo->model())->item(1)->setEnabled(false);
    trackingCard->addWidget(trackingCombo);

    QLabel* trackingHint = new QLabel(
        "Manuel : le comptage se fait a la telecommande, les cameras servent "
        "uniquement a guider le repositionnement des billes.",
        content
    );
    trackingHint->setWordWrap(true);
    trackingHint->setStyleSheet("color: " + kGray + "; font-size: 10px; background: transparent;");
    trackingCard->addWidget(trackingHint);

    // --- Camera ---
    QVBoxLayout* cameraCard = addSettingsCard(layout, content, "CAMERA");

    QPushButton* liveTableButton = new QPushButton("Table en direct...", content);
    liveTableButton->setStyleSheet(smallButtonStyle);
    connect(liveTableButton, &QPushButton::clicked, this, [this]()
        {
            LiveTableDialog dialog(this);
            dialog.exec();
        });
    cameraCard->addWidget(liveTableButton);

    // Chaque ligne = une PLACE au-dessus de la table (camera 1, 2, 3). La
    // camera branchee a cette place est retrouvee automatiquement (voir
    // CameraSetup) : on n'a plus a se soucier de son index systeme.
    const CameraSetup::Placements cameraPlacements = CameraSetup::placements();
    for (int position = 0; position < 3; ++position)
    {
        const CameraSetup::Placement slot = cameraPlacements[position];
        const int index = slot.openCvIndex;
        const bool detected = slot.present;

        QWidget* row = new QWidget(content);
        QHBoxLayout* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);

        QLabel* statusDot = new QLabel(row);
        statusDot->setFixedSize(10, 10);
        statusDot->setStyleSheet(
            "background-color: " + QString(detected ? kGreen : kRed) + "; border-radius: 5px;"
        );
        QLabel* statusText = new QLabel(
            CameraSetup::title(position) + " : " + (detected ? "detectee" : "non branchee"), row
        );
        statusText->setStyleSheet("color: " + kWhite + "; font-size: 12px; background: transparent;");
        statusText->setToolTip(CameraSetup::where(position));

        QPushButton* calibrateButton = new QPushButton("Calibrer...", row);
        calibrateButton->setStyleSheet(smallButtonStyle);
        calibrateButton->setEnabled(detected);
        connect(calibrateButton, &QPushButton::clicked, this, [this, position, index]()
            {
                launchCalibrationTool(this, position, index);
            });

        QPushButton* mireButton = new QPushButton("Mire...", row);
        mireButton->setStyleSheet(smallButtonStyle);
        mireButton->setEnabled(detected);
        connect(mireButton, &QPushButton::clicked, this, [this, index]()
            {
                CameraMireDialog dialog(index, this);
                dialog.exec();
            });

        rowLayout->addWidget(statusDot);
        rowLayout->addWidget(statusText, 1);
        rowLayout->addWidget(mireButton);
        rowLayout->addWidget(calibrateButton);
        cameraCard->addWidget(row);

        QLabel* whereLabel = new QLabel(
            "    " + CameraSetup::where(position)
            + (detected && !slot.deviceName.isEmpty() ? "  (" + slot.deviceName + ")" : QString()), content
        );
        whereLabel->setStyleSheet("color: " + kGray + "; font-size: 10px; background: transparent;");
        cameraCard->addWidget(whereLabel);
    }

    QLabel* cameraHint = new QLabel(
        "Chaque camera est reconnue par son port USB : rebranchee au meme port, elle retrouve sa place "
        "(camera 1 = cote baulk, 2 = centre, 3 = cote noire). Une camera jamais vue prend la premiere "
        "place libre ; on peut la changer dans la mire. Si un suivi camera est deja en cours, "
        "les cameras utilisees peuvent etre deja ouvertes ailleurs.",
        content
    );
    cameraHint->setWordWrap(true);
    cameraHint->setStyleSheet("color: " + kGray + "; font-size: 10px; background: transparent;");
    cameraCard->addWidget(cameraHint);

    // --- Dimensions de la table ---
    // Propres a chaque billard, enregistrees dans table.yml a cote de
    // settings.ini (voir TableDimensions).
    QVBoxLayout* tableCard = addSettingsCard(layout, content, "DIMENSIONS DE LA TABLE");

    const std::string dataFolder = QCoreApplication::applicationDirPath().toStdString();
    const TableDimensions table = TableDimensions::load(dataFolder);

    QLabel* playingLabel = new QLabel(content);
    playingLabel->setStyleSheet("color: " + kWhite + "; font-size: 12px; background: transparent;");

    auto addDimension = [&](const QString& text, int minimum, int maximum, int value) {
        QWidget* row = new QWidget(content);
        QHBoxLayout* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        QLabel* label = new QLabel(text, row);
        label->setStyleSheet("color: " + kWhite + "; font-size: 12px; background: transparent;");
        QSpinBox* box = new QSpinBox(row);
        box->setRange(minimum, maximum);
        box->setValue(value);
        box->setSuffix(" mm");
        box->setKeyboardTracking(false); // pas d'enregistrement en cours de frappe
        box->setStyleSheet(
            "QSpinBox { background-color: " + kBg + "; color: " + kWhite + ";"
            "border: 1px solid " + kBorder + "; border-radius: 4px; padding: 4px; }");
        rowLayout->addWidget(label, 1);
        rowLayout->addWidget(box);
        tableCard->addWidget(row);
        return box;
    };
    QSpinBox* lengthBox = addDimension("Longueur (jonction bande/bois)", 2500, 4000, table.junctionLengthMm);
    QSpinBox* widthBox = addDimension("Largeur (jonction bande/bois)", 1200, 2100, table.junctionWidthMm);
    QSpinBox* cushionBox = addDimension("Largeur d'une bande", 20, 80, table.cushionWidthMm);

    auto showPlaying = [playingLabel](const TableDimensions& current) {
        playingLabel->setText("Surface de jeu : "
            + QString::number(qRound(current.playingLengthCm() * 10)) + " x "
            + QString::number(qRound(current.playingWidthCm() * 10)) + " mm");
    };
    showPlaying(table);
    auto saveDimensions = [this, dataFolder, lengthBox, widthBox, cushionBox, showPlaying]() {
        TableDimensions current;
        current.junctionLengthMm = lengthBox->value();
        current.junctionWidthMm = widthBox->value();
        current.cushionWidthMm = cushionBox->value();
        if (!current.save(dataFolder))
        {
            showInfo(this, "Dimensions de la table", "Impossible d'enregistrer les dimensions.");
        }
        showPlaying(current);
    };
    for (QSpinBox* box : { lengthBox, widthBox, cushionBox })
    {
        connect(box, &QSpinBox::valueChanged, this, saveDimensions);
    }
    tableCard->addWidget(playingLabel);

    QLabel* tableHint = new QLabel(
        "Mesurez a la jonction entre la bande et le bois. Si vous changez ces "
        "cotes, recalibrez les cameras.", content);
    tableHint->setWordWrap(true);
    tableHint->setStyleSheet("color: " + kGray + "; font-size: 10px; background: transparent;");
    tableCard->addWidget(tableHint);

    // --- Logiciel ---
    QVBoxLayout* softwareCard = addSettingsCard(layout, content, "LOGICIEL");

    QLabel* versionLabel = new QLabel("Snooker Player -- Version 1.0.0", content);
    versionLabel->setStyleSheet("color: " + kWhite + "; font-size: 13px; background: transparent;");
    softwareCard->addWidget(versionLabel);

    QWidget* updateRow = new QWidget(content);
    QHBoxLayout* updateRowLayout = new QHBoxLayout(updateRow);
    updateRowLayout->setContentsMargins(0, 0, 0, 0);
    QPushButton* updateButton = new QPushButton("Rechercher une mise a jour", updateRow);
    updateButton->setStyleSheet(smallButtonStyle);
    connect(updateButton, &QPushButton::clicked, this, [this]()
        {
            showInfo(this, "Mise a jour",
                "Pas encore de mise a jour automatique : l'application n'est pour l'instant "
                "distribuee que depuis son code source (pas d'installateur ni de serveur de "
                "mise a jour). Cette fonctionnalite arrivera avec le premier vrai packaging "
                "de l'application.");
        });
    updateRowLayout->addWidget(updateButton);
    updateRowLayout->addStretch();
    softwareCard->addWidget(updateRow);

    // Pas de section "Donnees locales" ici : chaque action d'effacement
    // (historique des matchs, liste des joueurs, tournoi en cours) vit
    // desormais directement dans l'ecran concerne (panneau de match,
    // PlayersDialog, TournamentDialog) plutot que centralisee ici, sur
    // demande de l'utilisateur -- plus logique de trouver "effacer les
    // joueurs" dans l'ecran des joueurs que dans un fourre-tout Parametres.
    layout->addStretch();

    // Hors de la zone defilante (ajoute a `outer`, pas `layout`) : reste
    // visible et cliquable en permanence, plutot que d'etre enterre en
    // bas d'une liste de reglages qui s'est allongee (camera, logiciel).
    QPushButton* closeButton = new QPushButton("Fermer", this);
    closeButton->setStyleSheet(
        "QPushButton { background-color: " + kPanel + "; color: " + kWhite + ";"
        "border: 1px solid " + kBorder + "; border-radius: 5px; padding: 8px 16px; }"
        "QPushButton:hover { border-color: " + kGreen + "; }"
    );
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    QHBoxLayout* closeRow = new QHBoxLayout();
    closeRow->setContentsMargins(24, 8, 24, 16);
    closeRow->addStretch();
    closeRow->addWidget(closeButton);
    outer->addLayout(closeRow);
}
