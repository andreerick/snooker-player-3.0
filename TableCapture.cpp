#include "TableCapture.h"
#include <iostream>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <fstream>

namespace
{
    // La camera 2 couvre 97 cm centres sur la table (130->227 pour 357 cm).
    constexpr double kCenterZoneHalfCm = 48.5;
}

TableCapture::TableCapture(int overlapPixels)
{
    m_overlapPixels = overlapPixels;
}

cv::Mat TableCapture::trimOverlap(const cv::Mat& image, bool trimLeft, bool trimRight) const
{
    int half = m_overlapPixels / 2;
    int left = trimLeft ? half : 0;
    int right = trimRight ? half : 0;

    int newWidth = image.cols - left - right;
    if (newWidth <= 0)
    {
        std::cout << "Attention : overlapPixels trop grand pour la largeur de l'image." << std::endl;
        return image.clone();
    }

    cv::Rect roi(left, 0, newWidth, image.rows);
    return image(roi).clone();
}

void TableCapture::setTableDimensions(const TableDimensions& table)
{
    m_table = table;
}

bool TableCapture::loadCalibrations(const std::string& folderPath)
{
    bool all = true;
    for (int i = 0; i < 3; i++)
    {
        const std::string path = folderPath + "/camera_" + std::to_string(i) + ".yml";
        CameraCalibration calibration;
        if (std::ifstream(path).good())
        {
            calibration.loadFromFile(path);
        }
        m_calibrations[i] = calibration;
        all = all && calibration.isCalibrated();
    }
    return all;
}

bool TableCapture::isCalibrated() const
{
    return uncalibratedCameras().empty();
}

std::vector<int> TableCapture::uncalibratedCameras() const
{
    std::vector<int> missing;
    for (int i = 0; i < 3; i++)
    {
        if (!m_calibrations[i].isCalibrated())
        {
            missing.push_back(i + 1);
        }
    }
    return missing;
}

std::array<double, 4> TableCapture::zoneLimitsCm() const
{
    const double length = m_table.playingLengthCm();
    return { 0.0, length / 2.0 - kCenterZoneHalfCm, length / 2.0 + kCenterZoneHalfCm, length };
}

cv::Mat TableCapture::buildAvailableTableImage(const cv::Mat (&cameras)[3], double pixelsPerCm,
                                               double marginCm) const
{
    return projectOnTable(cameras, pixelsPerCm, marginCm);
}

cv::Mat TableCapture::projectOnTable(const cv::Mat* cameras, double pixelsPerCm, double marginCm) const
{
    const double s = pixelsPerCm;
    const double kTableLengthCm = m_table.playingLengthCm();
    const double kTableWidthCm = m_table.playingWidthCm();
    const std::array<double, 4> kZoneLimitCm = zoneLimitsCm();
    const cv::Size size(cvRound((kTableLengthCm + 2 * marginCm) * s), cvRound((kTableWidthCm + 2 * marginCm) * s));
    // (x depuis le baulk, y depuis le bord jaune) en cm -> pixels du plan.
    const cv::Mat toPlan = (cv::Mat_<double>(3, 3) <<
        -s, 0.0, (kTableLengthCm + marginCm) * s,
        0.0, s, marginCm * s,
        0.0, 0.0, 1.0);

    cv::Mat warped[3];
    cv::Mat seen[3];
    int type = -1;
    for (int i = 0; i < 3; i++)
    {
        if (cameras[i].empty() || !m_calibrations[i].isCalibrated())
        {
            continue;
        }
        type = cameras[i].type();
        const cv::Size calibrated = m_calibrations[i].imageSize();
        const cv::Mat resolution = (cv::Mat_<double>(3, 3) <<
            static_cast<double>(calibrated.width) / cameras[i].cols, 0.0, 0.0,
            0.0, static_cast<double>(calibrated.height) / cameras[i].rows, 0.0,
            0.0, 0.0, 1.0);
        const cv::Mat transform = toPlan * m_calibrations[i].homography() * resolution;
        cv::warpPerspective(cameras[i], warped[i], transform, size);
        cv::warpPerspective(cv::Mat(cameras[i].size(), CV_8U, cv::Scalar(255)), seen[i],
                            transform, size, cv::INTER_NEAREST);
    }

    if (type < 0)
    {
        return cv::Mat();
    }
    cv::Mat plan = cv::Mat::zeros(size, type);
    // D'abord tout ce que chaque camera voit (pour ne laisser aucun trou),
    // puis chacune reprend la main sur sa propre zone.
    for (int i = 0; i < 3; i++)
    {
        if (!warped[i].empty())
        {
            warped[i].copyTo(plan, seen[i]);
        }
    }
    for (int i = 0; i < 3; i++)
    {
        // Les zones des 2 bouts prennent aussi la bordure.
        const int left = i == 2 ? 0 : cvRound((kTableLengthCm - kZoneLimitCm[i + 1] + marginCm) * s);
        const int right = i == 0 ? size.width : cvRound((kTableLengthCm - kZoneLimitCm[i] + marginCm) * s);
        const cv::Rect zone(left, 0, right - left, size.height);
        if (!warped[i].empty())
        {
            warped[i](zone).copyTo(plan(zone), seen[i](zone));
        }
    }
    return plan;
}

cv::Mat TableCapture::buildFullTableImage(
    const cv::Mat& camera0,
    const cv::Mat& camera1,
    const cv::Mat& camera2
) const
{
    if (camera0.empty() || camera1.empty() || camera2.empty())
    {
        std::cout << "Erreur : au moins une des 3 images est vide." << std::endl;
        return cv::Mat();
    }

    if (isCalibrated())
    {
        const cv::Mat cameras[3] = { camera0, camera1, camera2 };
        return projectOnTable(cameras, kPixelsPerCm, 0.0);
    }

    // On s'assure que les 3 images ont la meme hauteur avant de les
    // coller cote a cote (sinon le resultat serait deforme/decale).
    int targetHeight = camera0.rows;
    cv::Mat cam0 = camera0;
    cv::Mat cam1 = camera1;
    cv::Mat cam2 = camera2;

    if (camera1.rows != targetHeight)
    {
        double scale = static_cast<double>(targetHeight) / camera1.rows;
        cv::resize(camera1, cam1, cv::Size(), scale, scale);
    }
    if (camera2.rows != targetHeight)
    {
        double scale = static_cast<double>(targetHeight) / camera2.rows;
        cv::resize(camera2, cam2, cv::Size(), scale, scale);
    }

    // Camera 0 (gauche) : on ne rogne que son bord droit (recouvrement avec camera 1).
    // Camera 1 (milieu) : on rogne les deux bords (recouvrement avec 0 et avec 2).
    // Camera 2 (droite) : on ne rogne que son bord gauche (recouvrement avec camera 1).
    cv::Mat left = trimOverlap(cam0, false, true);
    cv::Mat middle = trimOverlap(cam1, true, true);
    cv::Mat right = trimOverlap(cam2, true, false);

    cv::Mat fullImage;
    std::vector<cv::Mat> pieces = { left, middle, right };
    cv::hconcat(pieces, fullImage);

    return fullImage;
}

std::string TableCapture::saveSnapshot(const cv::Mat& fullTableImage, const std::string& folderPath, int shotNumber) const
{
    if (fullTableImage.empty())
    {
        std::cout << "Impossible de sauvegarder : image vide." << std::endl;
        return "";
    }

    std::time_t now = std::time(nullptr);
    std::tm localTime{};
#if defined(_WIN32)
    localtime_s(&localTime, &now);
#else
    localtime_r(&now, &localTime);
#endif

    std::ostringstream oss;
    oss << folderPath << "/table_";
    if (shotNumber >= 0)
    {
        oss << "coup" << std::setw(4) << std::setfill('0') << shotNumber << "_";
    }
    oss << std::put_time(&localTime, "%Y%m%d_%H%M%S") << ".png";

    std::string path = oss.str();

    bool ok = cv::imwrite(path, fullTableImage);
    if (!ok)
    {
        std::cout << "Echec de la sauvegarde dans : " << path << std::endl;
        return "";
    }

    std::cout << "Image complete de la table sauvegardee : " << path << std::endl;
    return path;
}