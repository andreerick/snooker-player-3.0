#include "CameraCalibrationDialog.h"
#include "CameraSetup.h"
#include "UiUtils.h"
#include "GuideDialog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QPixmap>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

#include <opencv2/videoio.hpp>

CameraCalibrationDialog::CameraCalibrationDialog(int position, int openCvIndex, QWidget* parent)
    : QDialog(parent), m_position(position), m_openCvIndex(openCvIndex)
{
    setWindowTitle("Calibrer - " + CameraSetup::title(position));
    setStyleSheet(
        "QDialog { background-color: #000000; } QLabel { color: #f5f5f5; font-size: 13px; }"
        "QSpinBox { background-color: #111316; color: #f5f5f5; border: 1px solid #2a2d31;"
        "border-radius: 4px; padding: 4px; }"
        "QPushButton { background-color: #111316; color: #f5f5f5; border: 1px solid #2a2d31;"
        "border-radius: 5px; padding: 8px 16px; } QPushButton:hover { border-color: #1a9000; }"
        "QPushButton:disabled { color: #55585e; }");
    applyDarkTitleBar(this);
    setMinimumWidth(520);

    const QString folder = QCoreApplication::applicationDirPath();
    const TableDimensions table = TableDimensions::load(folder.toStdString());

    QVBoxLayout* root = new QVBoxLayout(this);
    QLabel* intro = new QLabel(
        "Prenez d'abord vos mesures : longueur et largeur du billard (a la jonction entre la bande "
        "et le bois), largeur d'une bande et hauteur du bois. Saisissez-les ici. "
        "Posez les marqueurs aux places du manuel, ne laissez rien sur le bord, puis prenez la photo.", this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    QHBoxLayout* guide = new QHBoxLayout();
    for (const auto& [text, slide] : { std::pair{ "Guide : les QR codes", Guide::kQrCodes },
                                       std::pair{ "Guide : le calibrage", Guide::kCalibrage } })
    {
        QPushButton* button = new QPushButton(text, this);
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, this, [this, slide = slide]() { Guide::open(this, slide); });
        guide->addWidget(button);
    }
    guide->addStretch();
    root->addLayout(guide);

    // Une cote jamais saisie reste "a mesurer" : on n'en propose aucune.
    auto addValue = [&](const QString& text, int minimum, int maximum, int value, bool known) {
        QHBoxLayout* row = new QHBoxLayout();
        row->addWidget(new QLabel(text, this), 1);
        QSpinBox* box = new QSpinBox(this);
        box->setRange(known ? minimum : minimum - 1, maximum);
        box->setProperty("minimum_valide", minimum);
        box->setValue(known ? value : minimum - 1);
        if (!known) box->setSpecialValueText("a mesurer");
        box->setSuffix(" mm");
        row->addWidget(box);
        root->addLayout(row);
        // Une cote changee rend le calcul affiche perime.
        connect(box, &QSpinBox::valueChanged, this, [this]() {
            m_result = {};
            if (m_replace) m_replace->setEnabled(false);
            if (m_compute) m_compute->setEnabled(ready());
            if (m_verify) m_verify->setEnabled(ready());
        });
        return box;
    };
    const bool tableKnown = QFile::exists(folder + "/table.yml");
    m_length = addValue("Longueur du billard", 2500, 4000, table.junctionLengthMm, tableKnown);
    m_width = addValue("Largeur du billard", 1200, 2100, table.junctionWidthMm, tableKnown);
    m_cushion = addValue("Largeur d'une bande", 20, 80, table.cushionWidthMm, tableKnown);
    const QSettings settings(folder + "/settings.ini", QSettings::IniFormat);
    m_wood = addValue("Hauteur du bois au-dessus du tapis", 1, 80, settings.value("mire/bois").toInt(),
                      settings.contains("mire/bois"));

    // La hauteur depend de chaque installation : elle doit avoir ete saisie
    // dans la mire, on n'en suppose aucune.
    const bool heightKnown = settings.contains("mire/hauteur");
    QLabel* camera = new QLabel(heightKnown
        ? QString("Camera (reglee dans la mire) : hauteur %1 cm, inclinaison %2 degres.")
              .arg(settings.value("mire/hauteur").toDouble())
              .arg(settings.value(QString("mire/inclinaison_%1").arg(position), 0.0).toDouble())
        : QString("Hauteur des cameras inconnue : ouvrez d'abord la Mire et saisissez-la."), this);
    camera->setStyleSheet("color: #7a7f87; font-size: 11px;");
    root->addWidget(camera);

    m_report = new QLabel(this);
    m_report->setWordWrap(true);
    m_report->setMinimumHeight(90);
    root->addWidget(m_report);

    m_picture = new QLabel(this);
    m_picture->hide();
    root->addWidget(m_picture);

    QHBoxLayout* buttons = new QHBoxLayout();
    m_compute = new QPushButton("Prendre la photo et calculer", this);
    m_replace = new QPushButton("Remplacer le reglage", this);
    m_replace->setEnabled(false);
    m_verify = new QPushButton("Verifier l'alignement", this);
    m_verify->setAutoDefault(false);
    m_verify->setEnabled(ready());
    QPushButton* close = new QPushButton("Fermer", this);
    m_compute->setAutoDefault(false);
    m_compute->setEnabled(ready());
    m_replace->setAutoDefault(false);
    buttons->addWidget(m_compute);
    buttons->addWidget(m_replace);
    buttons->addWidget(m_verify);
    buttons->addStretch();
    buttons->addWidget(close);
    root->addLayout(buttons);

    connect(m_compute, &QPushButton::clicked, this, &CameraCalibrationDialog::compute);
    connect(m_replace, &QPushButton::clicked, this, &CameraCalibrationDialog::replace);
    connect(m_verify, &QPushButton::clicked, this, &CameraCalibrationDialog::verify);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
}

bool CameraCalibrationDialog::ready() const
{
    const QSettings settings(QCoreApplication::applicationDirPath() + "/settings.ini", QSettings::IniFormat);
    for (const QSpinBox* box : { m_length, m_width, m_cushion, m_wood })
    {
        if (!box || box->value() < box->property("minimum_valide").toInt()) return false;
    }
    return settings.contains("mire/hauteur");
}

TableDimensions CameraCalibrationDialog::dimensions() const
{
    TableDimensions table;
    table.junctionLengthMm = m_length->value();
    table.junctionWidthMm = m_width->value();
    table.cushionWidthMm = m_cushion->value();
    return table;
}

cv::Mat CameraCalibrationDialog::takePhoto()
{
    m_picture->hide();
    m_report->setText("Photo en cours...");
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    cv::Mat photo;
    {
        cv::VideoCapture capture(m_openCvIndex);
        if (capture.isOpened())
        {
            capture.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
            capture.set(cv::CAP_PROP_FRAME_WIDTH, 3840);
            capture.set(cv::CAP_PROP_FRAME_HEIGHT, 2160);
            // Les premieres images sont mal exposees.
            for (int i = 0; i < 20; ++i) capture.read(photo);
        }
    }
    QGuiApplication::restoreOverrideCursor();
    if (photo.empty())
    {
        m_report->setText("La camera ne donne pas d'image. Cliquez \"Autoriser\" si le Mac le demande, "
                          "puis recommencez.");
    }
    return photo;
}

MarkerCalibration::Camera CameraCalibrationDialog::cameraValues() const
{
    const QSettings settings(QCoreApplication::applicationDirPath() + "/settings.ini", QSettings::IniFormat);
    MarkerCalibration::Camera camera;
    camera.position = m_position;
    camera.heightCm = settings.value("mire/hauteur").toDouble();
    camera.tiltDeg = settings.value(QString("mire/inclinaison_%1").arg(m_position), 0.0).toDouble();
    camera.markerHeightMm = m_wood->value();
    return camera;
}

bool CameraCalibrationDialog::savedCalibration(cv::Mat& homography, cv::Size& imageSize) const
{
    const QString path = QCoreApplication::applicationDirPath() + QString("/camera_%1.yml").arg(m_position);
    if (!QFile::exists(path)) return false;
    cv::FileStorage file(path.toStdString(), cv::FileStorage::READ);
    file["homography"] >> homography;
    imageSize = cv::Size(3840, 2160);
    if (!file["image_width"].empty())
    {
        imageSize = cv::Size(static_cast<int>(file["image_width"]), static_cast<int>(file["image_height"]));
    }
    return !homography.empty();
}

QString CameraCalibrationDialog::showJunction(const cv::Mat& photo, const cv::Mat& homography,
                                              const cv::Size& imageSize, const TableDimensions& table)
{
    const MarkerCalibration::Junction junction =
        MarkerCalibration::checkJunction(photo, homography, imageSize, table, cameraValues());
    if (!junction.picture.empty())
    {
        const QImage image(junction.picture.data, junction.picture.cols, junction.picture.rows,
                           static_cast<int>(junction.picture.step), QImage::Format_BGR888);
        m_picture->setPixmap(QPixmap::fromImage(image).scaledToWidth(900, Qt::SmoothTransformation));
        m_picture->show();
    }
    auto line = [](const QString& side, const MarkerCalibration::JunctionSide& result) {
        if (!result.seen) return side + " : jonction non vue";
        QString text = side + QString(" : ecart %1 mm, %2 (de %3 a %4 cm)")
            .arg(result.worstMm, 0, 'f', 0)
            .arg(result.worstMm <= 5.0 ? "bon" : "A CORRIGER")
            .arg(result.fromCm, 0, 'f', 0)
            .arg(result.toCm, 0, 'f', 0);
        if (result.hidden) text += " - une partie est cachee par un objet";
        return text;
    };
    return "Jonction bande / bois (ligne rouge = place attendue) :\n" + line("cote jaune", junction.yellow)
        + "\n" + line("cote vert", junction.green);
}

void CameraCalibrationDialog::verify()
{
    cv::Mat homography;
    cv::Size imageSize;
    if (!savedCalibration(homography, imageSize))
    {
        m_report->setText("Cette camera n'a pas encore de reglage : calibrez-la d'abord.");
        return;
    }
    const cv::Mat photo = takePhoto();
    if (photo.empty()) return;
    m_report->setText(showJunction(photo, homography, imageSize, dimensions()));
    adjustSize();
}

void CameraCalibrationDialog::compute()
{
    m_replace->setEnabled(false);
    m_compute->setEnabled(false);
    m_verify->setEnabled(false);
    const cv::Mat photo = takePhoto();
    m_resultTable = dimensions();
    m_result = photo.empty() ? MarkerCalibration::Result{}
                             : MarkerCalibration::calibrate(photo, m_resultTable, cameraValues());
    m_compute->setEnabled(ready());
    m_verify->setEnabled(ready());
    if (photo.empty()) return;

    if (!m_result.ok)
    {
        m_report->setText(QString::fromStdString(m_result.error) + "\nL'ancien reglage n'a pas change.");
        return;
    }
    QStringList markers;
    for (const int id : m_result.markers) markers << QString::number(id);
    QString text = "Marqueurs vus : " + markers.join(", ")
        + QString("\nEcart entre les marqueurs en travers : %1 mm").arg(m_result.acrossMm, 0, 'f', 0);

    cv::Mat current;
    cv::Size currentSize(3840, 2160);
    savedCalibration(current, currentSize);
    const double difference = MarkerCalibration::largestDifferenceMm(
        current, currentSize, m_result.homography, m_result.imageSize, m_resultTable, m_position);
    text += difference < 0 ? QString("\nCette camera n'avait pas de reglage.")
                           : QString("\nDifference avec le reglage actuel : jusqu'a %1 mm").arg(difference, 0, 'f', 0);
    text += "\n\nRien n'est encore change. \"Remplacer le reglage\" l'enregistre (une copie de l'ancien "
            "est gardee). Controlez ensuite les raccords avec la bille blanche.";
    text += "\n\n" + showJunction(photo, m_result.homography, m_result.imageSize, m_resultTable);
    m_report->setText(text);
    m_replace->setEnabled(true);
    adjustSize();
}

void CameraCalibrationDialog::replace()
{
    if (!m_result.ok) return;
    const QString folder = QCoreApplication::applicationDirPath();
    const QString path = folder + QString("/camera_%1.yml").arg(m_position);
    if (QFile::exists(path))
    {
        const QString copy = folder + QString("/camera_%1_avant_%2.yml")
            .arg(m_position).arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
        if (!QFile::copy(path, copy))
        {
            m_report->setText("Impossible de garder une copie de l'ancien reglage : rien n'a ete change.");
            return;
        }
    }
    bool saved = false;
    {
        cv::FileStorage file(path.toStdString(), cv::FileStorage::WRITE);
        if (file.isOpened())
        {
            file << "homography" << m_result.homography;
            file << "image_width" << m_result.imageSize.width;
            file << "image_height" << m_result.imageSize.height;
            saved = true;
        }
    }
    saved = saved && m_resultTable.save(folder.toStdString());
    if (!saved)
    {
        m_report->setText("Impossible d'enregistrer le reglage.");
        return;
    }
    QSettings settings(folder + "/settings.ini", QSettings::IniFormat);
    settings.setValue("mire/bois", m_wood->value());
    m_replace->setEnabled(false);
    m_report->setText("Nouveau reglage enregistre. L'ancien est garde a cote.");
}
