#pragma once

#include "MarkerCalibration.h"

#include <QDialog>

class QLabel;
class QPushButton;
class QSpinBox;

// =====================================================================
// CameraCalibrationDialog ("Calibrer...")
// ---------------------------------------------------------------------
// Demande les cotes du billard, prend une photo avec la camera, calcule
// le reglage a partir des marqueurs et montre le resultat. L'ancien
// reglage n'est remplace qu'avec l'accord de l'utilisateur, et une copie
// en est gardee.
// =====================================================================
class CameraCalibrationDialog : public QDialog
{
    Q_OBJECT

public:
    CameraCalibrationDialog(int position, int openCvIndex, QWidget* parent = nullptr);

private:
    void compute();
    void replace();
    void verify();                   // controle du reglage enregistre
    cv::Mat takePhoto();
    MarkerCalibration::Camera cameraValues() const;
    QString showJunction(const cv::Mat& photo, const cv::Mat& homography, const cv::Size& imageSize,
                         const TableDimensions& table);
    bool savedCalibration(cv::Mat& homography, cv::Size& imageSize) const;
    TableDimensions dimensions() const;
    bool ready() const;   // toutes les mesures sont saisies

    int m_position;
    int m_openCvIndex;
    MarkerCalibration::Result m_result;
    TableDimensions m_resultTable;   // cotes utilisees pour m_result

    QSpinBox* m_length = nullptr;
    QSpinBox* m_width = nullptr;
    QSpinBox* m_cushion = nullptr;
    QSpinBox* m_wood = nullptr;
    QLabel* m_report = nullptr;
    QPushButton* m_compute = nullptr;
    QPushButton* m_replace = nullptr;
    QPushButton* m_verify = nullptr;
    QLabel* m_picture = nullptr;
};
