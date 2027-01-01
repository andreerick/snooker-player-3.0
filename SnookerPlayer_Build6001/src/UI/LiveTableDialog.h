#pragma once

#include "BallDetector.h"
#include "RedPotCounter.h"
#include "TableCapture.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QString>
#include <opencv2/videoio.hpp>

class QLabel;
class QTimer;
class QCheckBox;
class QPushButton;

// =====================================================================
// LiveTableDialog ("Table en direct")
// ---------------------------------------------------------------------
// Montre la table entiere vue de dessus, assemblee en direct a partir des
// cameras branchees (voir TableCapture) : baulk a droite, bord jaune en
// haut. Sert a verifier les calibrages et les raccords entre les zones.
// Fonctionne aussi avec une ou deux cameras : le reste reste noir.
// N'ecrit rien et ne modifie aucun calibrage. Ouvre les cameras en
// direct : si un suivi camera est en cours, elles peuvent etre occupees.
// =====================================================================
class LiveTableDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LiveTableDialog(QWidget* parent = nullptr);

private:
    void tick();
    void drawZones(cv::Mat& plan) const;
    // Images des cameras telles quelles, cote a cote (sans assemblage).
    cv::Mat sideBySide(const cv::Mat (&frames)[3]) const;
    void showImage(const cv::Mat& image);
    // Compte les rouges empochees et ecrit le nom de chaque bille sur la vue.
    void countReds(const cv::Mat (&frames)[3], cv::Mat& view);

    TableCapture m_tableCapture;
    cv::VideoCapture m_captures[3];
    QString m_states[3];     // etat affiche pour chaque camera
    QString m_dates[3];      // date du calibrage
    bool m_live[3] = { false, false, false };  // a fourni la derniere image

    QTimer* m_timer = nullptr;
    QLabel* m_video = nullptr;
    QLabel* m_status = nullptr;
    QCheckBox* m_zonesBox = nullptr;
    QCheckBox* m_rawBox = nullptr;
    bool m_calibrated[3] = { false, false, false };
    QCheckBox* m_countBox = nullptr;
    QLabel* m_count = nullptr;
    QPushButton* m_resetButton = nullptr;
    BallDetector m_detector;
    RedPotCounter m_counter;
    QElapsedTimer m_countClock;
    int m_countedCameras = -1;   // cameras vues a la derniere image comptee
    QElapsedTimer m_clock;
    double m_rate = 0.0;     // images assemblees par seconde
};
