#include "LiveTableDialog.h"
#include "CameraSetup.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>

namespace
{
    // 5 pixels par cm : assez fin a l'ecran, et plus rapide qu'a 10.
    constexpr double kViewPixelsPerCm = 5.0;
}

LiveTableDialog::LiveTableDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("Table en direct");
    setStyleSheet("QDialog { background-color: #000000; } QLabel, QCheckBox { color: #ffffff; font-size: 12px; }");
    resize(1240, 760);

    QVBoxLayout* root = new QVBoxLayout(this);

    m_video = new QLabel(this);
    m_video->setAlignment(Qt::AlignCenter);
    m_video->setMinimumSize(800, 400);
    // Sans cela, chaque image affichee ferait grandir la fenetre.
    m_video->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    root->addWidget(m_video, 1);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    QHBoxLayout* bottom = new QHBoxLayout();
    m_zonesBox = new QCheckBox("Montrer les limites des zones", this);
    m_zonesBox->setChecked(true);
    bottom->addWidget(m_zonesBox);
    bottom->addStretch();
    QPushButton* closeButton = new QPushButton("Fermer", this);
    closeButton->setStyleSheet(
        "QPushButton { background-color: #111316; color: #ffffff; border: 1px solid #2a2d31;"
        "border-radius: 5px; padding: 8px 16px; } QPushButton:hover { border-color: #1a9000; }");
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    bottom->addWidget(closeButton);
    root->addLayout(bottom);

    const QString dataFolder = QCoreApplication::applicationDirPath();
    m_tableCapture.setTableDimensions(TableDimensions::load(dataFolder.toStdString()));
    m_tableCapture.loadCalibrations(dataFolder.toStdString());
    const std::vector<int> missing = m_tableCapture.uncalibratedCameras();

    const CameraSetup::Placements placements = CameraSetup::placements();
    for (int i = 0; i < 3; ++i)
    {
        const bool calibrated = std::find(missing.begin(), missing.end(), i + 1) == missing.end();
        if (calibrated)
        {
            const QFileInfo file(dataFolder + QString("/camera_%1.yml").arg(i));
            m_dates[i] = file.lastModified().toString("dd/MM/yyyy");
        }

        if (!placements[i].present)
        {
            m_states[i] = "non branchee";
        }
        else if (!calibrated)
        {
            m_states[i] = "pas de calibrage";
        }
        else if (!m_captures[i].open(placements[i].openCvIndex))
        {
            m_states[i] = "impossible d'ouvrir (un suivi camera est-il en cours ?)";
        }
        else
        {
            m_captures[i].set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
            m_captures[i].set(cv::CAP_PROP_FRAME_WIDTH, 1920);
            m_captures[i].set(cv::CAP_PROP_FRAME_HEIGHT, 1080);
        }
    }

    m_timer = new QTimer(this);
    m_timer->setInterval(200);
    connect(m_timer, &QTimer::timeout, this, &LiveTableDialog::tick);
    m_timer->start();
}

void LiveTableDialog::tick()
{
    cv::Mat frames[3];
    QStringList lines;
    for (int i = 0; i < 3; ++i)
    {
        m_live[i] = false;
        QString state = m_states[i];
        if (m_captures[i].isOpened())
        {
            cv::Mat frame;
            if (!m_captures[i].read(frame) || frame.empty())
            {
                state = "pas d'image";
            }
            else if (std::abs(static_cast<double>(frame.cols) / frame.rows - 16.0 / 9.0) > 0.02)
            {
                // Les calibrages sont faits en 16/9 : un autre format fausserait tout.
                state = QString("format d'image inattendu (%1 x %2)").arg(frame.cols).arg(frame.rows);
            }
            else
            {
                frames[i] = frame;
                m_live[i] = true;
                state = "en direct, calibrage du " + m_dates[i];
            }
        }
        lines << CameraSetup::title(i) + " : " + state;
    }

    if (m_clock.isValid())
    {
        const double seconds = m_clock.restart() / 1000.0;
        if (seconds > 0.0)
        {
            m_rate = m_rate == 0.0 ? 1.0 / seconds : 0.8 * m_rate + 0.2 / seconds;
        }
    }
    else
    {
        m_clock.start();
    }

    cv::Mat plan = m_tableCapture.buildAvailableTableImage(frames, kViewPixelsPerCm);
    if (plan.empty())
    {
        m_video->setText("Aucune camera disponible.");
        m_status->setText(lines.join("\n"));
        return;
    }
    if (m_zonesBox->isChecked())
    {
        drawZones(plan);
    }

    lines << QString("%1 images par seconde").arg(m_rate, 0, 'f', 1);
    m_status->setText(lines.join("\n"));

    cv::Mat rgb;
    cv::cvtColor(plan, rgb, cv::COLOR_BGR2RGB);
    const QImage image(rgb.data, rgb.cols, rgb.rows, static_cast<int>(rgb.step), QImage::Format_RGB888);
    m_video->setPixmap(QPixmap::fromImage(image).scaled(
        m_video->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void LiveTableDialog::drawZones(cv::Mat& plan) const
{
    const std::array<double, 4> limits = m_tableCapture.zoneLimitsCm();
    const double length = limits[3];
    // Baulk a droite : une distance depuis le baulk se compte depuis la droite.
    auto column = [&](double cm) { return cvRound((length - cm) * kViewPixelsPerCm); };

    for (int i = 1; i <= 2; ++i)
    {
        cv::line(plan, { column(limits[i]), 0 }, { column(limits[i]), plan.rows - 1 },
                 cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
    }
    for (int i = 0; i < 3; ++i)
    {
        const std::string label = "Camera " + std::to_string(i + 1) + (m_live[i] ? "" : " : pas d'image");
        const int left = column(limits[i + 1]);
        cv::putText(plan, label, { left + 12, 28 }, cv::FONT_HERSHEY_SIMPLEX, 0.7,
                    cv::Scalar(255, 255, 255), 2, cv::LINE_AA);
    }
}
