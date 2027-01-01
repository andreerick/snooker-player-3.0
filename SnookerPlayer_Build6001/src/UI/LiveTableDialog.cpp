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
    // Bordure autour de la surface de jeu : bande + bois, pour voir les poches.
    constexpr double kViewMarginCm = 15.0;
}

LiveTableDialog::LiveTableDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("Table en direct");
    setStyleSheet("QDialog { background-color: #000000; } QLabel, QCheckBox { color: #ffffff; font-size: 12px; }");
    resize(1240, 760);

    QVBoxLayout* root = new QVBoxLayout(this);

    m_count = new QLabel(this);
    m_count->setAlignment(Qt::AlignCenter);
    m_count->setStyleSheet("color: #ffe000; font-size: 34px; font-weight: bold;");
    m_count->hide();
    root->addWidget(m_count);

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
    m_rawBox = new QCheckBox("Voir les videos des cameras (sans assemblage)", this);
    bottom->addWidget(m_rawBox);
    m_zonesBox = new QCheckBox("Montrer les limites des zones", this);
    m_zonesBox->setChecked(true);
    bottom->addWidget(m_zonesBox);
    m_countBox = new QCheckBox("Compter les rouges empochees", this);
    m_countBox->setToolTip("Le total se met a jour quand les billes sont arretees et que personne "
                           "n'est au-dessus de la table. Une rouge retiree a la main est comptee aussi.");
    bottom->addWidget(m_countBox);
    m_resetButton = new QPushButton("Remettre a zero", this);
    m_resetButton->setStyleSheet(
        "QPushButton { background-color: #111316; color: #ffffff; border: 1px solid #2a2d31;"
        "border-radius: 5px; padding: 8px 16px; } QPushButton:hover { border-color: #1a9000; }");
    m_resetButton->hide();
    bottom->addWidget(m_resetButton);
    connect(m_resetButton, &QPushButton::clicked, this, [this]() { m_counter.reset(); });
    connect(m_countBox, &QCheckBox::toggled, this, [this](bool on) {
        m_counter.reset();
        m_countedCameras = -1;
        m_countClock.start();
        m_count->setText("Rouges empochees : 0");
        m_count->setVisible(on);
        m_resetButton->setVisible(on);
        m_timer->setInterval(on ? 100 : 200);
    });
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
        m_calibrated[i] = calibrated;
        if (calibrated)
        {
            const QFileInfo file(dataFolder + QString("/camera_%1.yml").arg(i));
            m_dates[i] = file.lastModified().toString("dd/MM/yyyy");
        }

        if (!placements[i].present)
        {
            m_states[i] = "non branchee";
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
                m_live[i] = m_calibrated[i];
                state = m_calibrated[i] ? "en direct, calibrage du " + m_dates[i]
                                        : QString("en direct, pas de calibrage (absente de l'assemblage)");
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

    lines << QString("%1 images par seconde").arg(m_rate, 0, 'f', 1);
    m_status->setText(lines.join("\n"));

    const bool raw = m_rawBox->isChecked();
    m_zonesBox->setEnabled(!raw);
    cv::Mat view = raw ? sideBySide(frames)
                       : m_tableCapture.buildAvailableTableImage(frames, kViewPixelsPerCm, kViewMarginCm);
    if (view.empty())
    {
        m_video->setText("Aucune camera disponible.");
        return;
    }
    if (!raw && m_zonesBox->isChecked())
    {
        drawZones(view);
    }
    if (m_countBox->isChecked())
    {
        cv::Mat none;
        countReds(frames, raw ? none : view);
    }
    showImage(view);
}

void LiveTableDialog::countReds(const cv::Mat (&frames)[3], cv::Mat& view)
{
    // Image de travail d'environ 1280 pixels de large, sans bordure.
    const double scale = 1280.0 / m_tableCapture.zoneLimitsCm()[3];
    const cv::Mat table = m_tableCapture.buildAvailableTableImage(frames, scale);
    if (table.empty())
    {
        return;
    }

    int cameras = 0;
    for (int i = 0; i < 3; ++i)
    {
        if (m_live[i]) cameras |= 1 << i;
    }
    if (cameras != m_countedCameras)
    {
        m_counter.rebase();
        m_countedCameras = cameras;
    }

    const std::vector<DetectedBall> balls = m_detector.detectBallsCombined(table, 8, 40);
    const bool person = m_detector.personOnTable(table);
    m_counter.update(balls, person, m_countClock.elapsed() / 1000.0);

    QString text = QString("Rouges empochees : %1").arg(m_counter.potted());
    text += m_counter.upToDate() ? "  -  compte a jour"
                                 : (person ? "  -  joueur sur la table..." : "  -  billes en mouvement...");
    if (cameras != 7)
    {
        text += "\nAttention : une partie de la table n'est pas vue, le compte peut etre faux.";
    }
    m_count->setTextFormat(Qt::PlainText);
    m_count->setText(text);

    if (view.empty())
    {
        return;
    }
    const double ratio = kViewPixelsPerCm / scale;
    const double margin = kViewMarginCm * kViewPixelsPerCm;
    for (const auto& ball : balls)
    {
        const cv::Point center(cvRound(ball.pixelPosition.x * ratio + margin),
                               cvRound(ball.pixelPosition.y * ratio + margin));
        cv::circle(view, center, cvRound(ball.radius * ratio) + 4, cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
        cv::putText(view, ball.colorName, center + cv::Point(-28, -24), cv::FONT_HERSHEY_SIMPLEX, 0.6,
                    cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
    }
}

cv::Mat LiveTableDialog::sideBySide(const cv::Mat (&frames)[3]) const
{
    std::vector<cv::Mat> images;
    for (int i = 0; i < 3; ++i)
    {
        if (frames[i].empty())
        {
            continue;
        }
        cv::Mat small;
        cv::resize(frames[i], small, cv::Size(960, 540), 0, 0, cv::INTER_AREA);
        cv::putText(small, "Camera " + std::to_string(i + 1), { 16, 40 }, cv::FONT_HERSHEY_SIMPLEX, 1.1,
                    cv::Scalar(255, 255, 255), 3, cv::LINE_AA);
        // Trait noir pour separer deux images voisines.
        if (!images.empty())
        {
            images.push_back(cv::Mat::zeros(540, 8, small.type()));
        }
        images.push_back(small);
    }
    cv::Mat result;
    if (!images.empty())
    {
        cv::hconcat(images, result);
    }
    return result;
}

void LiveTableDialog::showImage(const cv::Mat& image)
{
    cv::Mat rgb;
    cv::cvtColor(image, rgb, cv::COLOR_BGR2RGB);
    const QImage picture(rgb.data, rgb.cols, rgb.rows, static_cast<int>(rgb.step), QImage::Format_RGB888);
    m_video->setPixmap(QPixmap::fromImage(picture).scaled(
        m_video->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void LiveTableDialog::drawZones(cv::Mat& plan) const
{
    const std::array<double, 4> limits = m_tableCapture.zoneLimitsCm();
    const double length = limits[3];
    // Baulk a droite : une distance depuis le baulk se compte depuis la droite.
    auto column = [&](double cm) { return cvRound((length - cm + kViewMarginCm) * kViewPixelsPerCm); };

    for (int i = 1; i <= 2; ++i)
    {
        cv::line(plan, { column(limits[i]), 0 }, { column(limits[i]), plan.rows - 1 },
                 cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
    }
    for (int i = 0; i < 3; ++i)
    {
        const std::string label = "Camera " + std::to_string(i + 1) + (m_live[i] ? "" : " : pas d'image");
        const int left = i == 2 ? 0 : column(limits[i + 1]);
        cv::putText(plan, label, { left + 12, 28 }, cv::FONT_HERSHEY_SIMPLEX, 0.7,
                    cv::Scalar(255, 255, 255), 2, cv::LINE_AA);
    }
}
