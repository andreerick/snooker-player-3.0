#pragma once

#include "TuningExercises.h"

#include <QDialog>
#include <optional>
#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QTimer;
class QVBoxLayout;
class TuningTableView;

// =====================================================================
// TuningDialog ("Exercices de reglage")
// ---------------------------------------------------------------------
// Les exercices de TuningExercises, un par un a l'ecran : le dessin montre
// ou poser les billes, "Verifier" prend la photo et compare. Les photos et
// les resultats sont gardes dans le dossier "reglage" a cote de
// l'application. Ne modifie aucun calibrage.
// =====================================================================
class TuningDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TuningDialog(QWidget* parent = nullptr);
    void done(int result) override;

private:
    struct State
    {
        std::vector<std::optional<TuningExercises::Match>> matches; // un par bille demandee
        std::vector<TuningExercises::Found> extras[3];              // par camera
        int reds = -1;                                              // paquet compte
        bool checked = false;
        std::vector<double> tape;                                   // mesures au metre, 0 = vide
        int potted = -1;
        int counted = -1;
    };

    void showStep(int index);
    void refresh();
    void startCheck();
    void check();
    void clearStep();
    // Cameras necessaires a cette etape.
    std::vector<int> camerasOf(const TuningExercises::Step& step) const;
    // "bon", "a revoir" ou "" (pas fini).
    QString statusOf(int index) const;
    QString reportOf(int index) const;
    QString placesOf(const TuningExercises::Step& step) const;
    void record();
    void updateTitles();

    std::vector<TuningExercises::Step> m_steps;
    std::vector<State> m_states;
    TableDimensions m_table;
    TableCapture m_capture;
    QString m_folder;        // dossier des donnees de l'application
    QString m_message;       // dernier probleme de camera
    int m_index = 0;
    int m_countdown = 0;
    bool m_unsaved = false;  // mesures saisies mais pas encore notees

    QComboBox* m_choice = nullptr;
    QLabel* m_instructions = nullptr;
    QLabel* m_places = nullptr;
    TuningTableView* m_view = nullptr;
    QLabel* m_report = nullptr;
    QWidget* m_entries = nullptr;
    QVBoxLayout* m_entriesLayout = nullptr;
    std::vector<QLabel*> m_differences;
    QPushButton* m_previous = nullptr;
    QPushButton* m_check = nullptr;
    QPushButton* m_live = nullptr;
    QPushButton* m_clear = nullptr;
    QPushButton* m_next = nullptr;
    QCheckBox* m_delay = nullptr;
    QTimer* m_timer = nullptr;
};
