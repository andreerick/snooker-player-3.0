#include "MarkerCalibration.h"

#include <opencv2/calib3d.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/objdetect/aruco_detector.hpp>

#include <algorithm>
#include <cmath>
#include <map>

namespace
{
    constexpr double kBallCentreCm = 2.625; // bille de 52,5 mm

    double median(std::vector<double> values)
    {
        std::sort(values.begin(), values.end());
        return values[values.size() / 2];
    }

    // Teinte du tapis : la plus frequente parmi les couleurs vives au
    // centre de l'image.
    int clothHue(const cv::Mat& hsv)
    {
        const cv::Rect middle(hsv.cols / 4, hsv.rows / 4, hsv.cols / 2, hsv.rows / 2);
        int count[180] = {};
        for (int y = middle.y; y < middle.y + middle.height; y += 4)
        {
            for (int x = middle.x; x < middle.x + middle.width; x += 4)
            {
                const cv::Vec3b p = hsv.at<cv::Vec3b>(y, x);
                if (p[1] > 100 && p[2] > 55) ++count[p[0]];
            }
        }
        return static_cast<int>(std::max_element(count, count + 180) - count);
    }

    // Points (pixels) ou le tapis commence en venant du bois, tous les
    // centimetres de firstX a lastX, cote jaune (0) et cote vert (1).
    // On evite les poches et les abords des cartes (`cards`, en cm).
    void junctionPoints(const cv::Mat& hsv, int hue, const cv::Mat& homography, const TableDimensions& table,
                        double firstX, double lastX, const std::vector<double>& cards,
                        std::vector<cv::Point2f> (&edges)[2])
    {
        const double cushion = table.cushionWidthMm / 10.0;
        const double length = table.playingLengthCm();
        const double width = table.playingWidthCm();
        const cv::Mat inverse = homography.inv();
        for (double x = firstX; x <= lastX; x += 1.0)
        {
            if (std::abs(x) < 15 || std::abs(x - length / 2) < 15 || std::abs(x - length) < 15) continue;
            bool card = false;
            for (const double markerX : cards) card = card || std::abs(x - markerX) < 7;
            if (card) continue;
            for (int side = 0; side < 2; ++side)
            {
                std::vector<cv::Point2f> path;
                for (double out = cushion + 11.0; out > cushion - 12.0; out -= 0.1)
                {
                    path.emplace_back(static_cast<float>(x),
                                      static_cast<float>(side == 0 ? -out : width + out));
                }
                std::vector<cv::Point2f> pixels;
                cv::perspectiveTransform(path, pixels, inverse);
                int run = 0;
                bool outsideSeen = false;
                for (size_t i = 0; i < pixels.size(); ++i)
                {
                    const cv::Point p(cvRound(pixels[i].x), cvRound(pixels[i].y));
                    if (p.x < 0 || p.y < 0 || p.x >= hsv.cols || p.y >= hsv.rows) { run = 0; continue; }
                    const cv::Vec3b c = hsv.at<cv::Vec3b>(p);
                    const bool cloth = std::abs(c[0] - hue) <= 20 && c[1] > 100 && c[2] > 55;
                    outsideSeen = outsideSeen || !cloth;
                    run = cloth ? run + 1 : 0;
                    if (run == 8) // 8 mm de tapis d'affilee
                    {
                        if (outsideSeen && i >= 7) edges[side].push_back(pixels[i - 7]);
                        break;
                    }
                }
            }
        }
    }

    // Zone de table vue par chaque camera (cm depuis le bord de bande baulk).
    void zone(int position, const TableDimensions& table, double& from, double& to)
    {
        from = position == 0 ? 0.0 : position == 1 ? 110.0 : 235.0;
        to = position == 0 ? 124.0 : position == 1 ? 245.0 : table.playingLengthCm();
    }
}

namespace MarkerCalibration
{
    Marker markerPlan(int id)
    {
        switch (id)
        {
        case 1: return { 200, false, true };
        case 2: return { 1180, false, true };
        case 3: return { 200, false, false };
        case 4: return { 1180, false, false };
        case 5: return { 1680, false, true };
        case 6: return { 1680, true, false };
        case 7: return { 1180, true, true };
        case 8: return { 200, true, true };
        case 9: return { 1180, true, false };
        case 10: return { 200, true, false };
        default: return {};
        }
    }

    Result calibrate(const cv::Mat& photo, const TableDimensions& table, const Camera& camera)
    {
        Result result;
        if (photo.empty())
        {
            result.error = "Pas d'image.";
            return result;
        }
        result.imageSize = photo.size();
        const double cushion = table.cushionWidthMm / 10.0;
        const double length = table.playingLengthCm();
        const double width = table.playingWidthCm();

        cv::aruco::DetectorParameters parameters;
        parameters.cornerRefinementMethod = cv::aruco::CORNER_REFINE_SUBPIX;
        const cv::aruco::ArucoDetector detector(
            cv::aruco::getPredefinedDictionary(cv::aruco::DICT_4X4_50), parameters);
        std::vector<std::vector<cv::Point2f>> corners;
        std::vector<int> ids;
        detector.detectMarkers(photo, corners, ids);

        std::map<int, cv::Point2f> seen;
        std::map<int, double> markerSize;
        for (size_t i = 0; i < ids.size(); ++i)
        {
            if (ids[i] < 1 || ids[i] > 10) continue;
            cv::Point2f centre(0.f, 0.f);
            for (const auto& corner : corners[i]) centre += corner * 0.25f;
            seen[ids[i]] = centre;
            markerSize[ids[i]] = cv::norm(corners[i][0] - corners[i][1]);
        }
        int yellow = 0, green = 0;
        std::vector<cv::Point2f> imagePoints;
        std::vector<double> along;
        std::vector<bool> isYellow;
        for (const auto& entry : seen)
        {
            const Marker marker = markerPlan(entry.first);
            const double fromBaulk = marker.fromBlackEnd
                ? table.junctionLengthMm - marker.fromEndMm : marker.fromEndMm;
            imagePoints.push_back(entry.second);
            along.push_back(fromBaulk / 10.0 - cushion);
            isYellow.push_back(marker.yellowSide);
            result.markers.push_back(entry.first);
            (marker.yellowSide ? yellow : green)++;
        }
        if (yellow < 2 || green < 2)
        {
            result.error = "Il faut au moins 2 marqueurs vus de chaque cote de la table.";
            return result;
        }

        // Position en travers : depart a 6 cm hors du tapis, puis ajustee.
        double yYellow = -cushion - 2.0;
        double yGreen = width + cushion + 2.0;
        auto solve = [&]() {
            std::vector<cv::Point2f> target;
            for (size_t i = 0; i < along.size(); ++i)
            {
                target.emplace_back(static_cast<float>(along[i]),
                                    static_cast<float>(isYellow[i] ? yYellow : yGreen));
            }
            return cv::findHomography(imagePoints, target, 0);
        };
        cv::Mat homography = solve();
        if (homography.empty())
        {
            result.error = "Calcul impossible : marqueurs mal places.";
            return result;
        }

        // Jonctions bande/bois : en venant de l'exterieur, premier point ou
        // le tapis commence. Reperees une fois pour toutes dans l'image.
        cv::Mat hsv;
        cv::cvtColor(photo, hsv, cv::COLOR_BGR2HSV);
        const int hue = clothHue(hsv);
        const double firstX = *std::min_element(along.begin(), along.end());
        const double lastX = *std::max_element(along.begin(), along.end());
        std::vector<cv::Point2f> edges[2];
        junctionPoints(hsv, hue, homography, table, firstX, lastX, along, edges);
        if (edges[0].size() < 20 || edges[1].size() < 20)
        {
            result.error = "Les jonctions bande / bois ne sont pas assez visibles des deux cotes.";
            return result;
        }

        for (int iteration = 0; iteration < 30; ++iteration)
        {
            std::vector<double> found[2];
            for (int side = 0; side < 2; ++side)
            {
                std::vector<cv::Point2f> onTable;
                cv::perspectiveTransform(edges[side], onTable, homography);
                for (const auto& p : onTable) found[side].push_back(p.y);
            }
            yYellow -= median(found[0]) - (-cushion);
            yGreen -= median(found[1]) - (width + cushion);
            homography = solve();
        }
        result.acrossMm = (yGreen - yYellow) * 10.0;
        const double beyond = result.acrossMm / 10.0 - (width + 2 * cushion);
        if (beyond < 0.0 || beyond > 30.0)
        {
            result.error = "Resultat incoherent : verifiez les cotes du billard et la place des marqueurs.";
            return result;
        }

        // Des marqueurs vus sur le bois vers le centre des billes (plus bas).
        const double markerCm = camera.markerHeightMm / 10.0;
        const cv::Point2f centre(photo.cols / 2.0f, photo.rows / 2.0f);
        std::vector<cv::Point2f> aim;
        cv::perspectiveTransform(std::vector<cv::Point2f>{ centre, centre - cv::Point2f(0.f, 100.f) }, aim, homography);
        cv::Point2f up = aim[1] - aim[0];
        up *= 1.0f / static_cast<float>(cv::norm(up));
        const cv::Point2f nadir = aim[0]
            - up * static_cast<float>((camera.heightCm - markerCm) * std::tan(camera.tiltDeg * CV_PI / 180.0));
        const double k = (camera.heightCm - kBallCentreCm) / (camera.heightCm - markerCm);
        const cv::Mat correction = (cv::Mat_<double>(3, 3) << k, 0, nadir.x * (1 - k),
                                                              0, k, nadir.y * (1 - k), 0, 0, 1);
        result.homography = correction * homography;
        result.ok = true;
        return result;
    }

    Junction checkJunction(const cv::Mat& photo, const cv::Mat& homography, const cv::Size& imageSize,
                           const TableDimensions& table, const Camera& camera)
    {
        Junction junction;
        if (photo.empty() || homography.empty() || imageSize.empty()) return junction;
        const double cushion = table.cushionWidthMm / 10.0;
        const double width = table.playingWidthCm();

        // Le reglage vise le centre des billes : on revient a la hauteur du
        // bois (inverse de la correction faite dans calibrate()).
        const cv::Mat scale = (cv::Mat_<double>(3, 3) << static_cast<double>(imageSize.width) / photo.cols, 0, 0,
                                                         0, static_cast<double>(imageSize.height) / photo.rows, 0,
                                                         0, 0, 1);
        const cv::Mat atBalls = homography * scale;
        const double markerCm = camera.markerHeightMm / 10.0;
        const double k = (camera.heightCm - kBallCentreCm) / (camera.heightCm - markerCm);
        const cv::Point2f centre(photo.cols / 2.0f, photo.rows / 2.0f);
        std::vector<cv::Point2f> aim;
        cv::perspectiveTransform(std::vector<cv::Point2f>{ centre, centre - cv::Point2f(0.f, 100.f) }, aim, atBalls);
        cv::Point2f up = aim[1] - aim[0];
        up *= 1.0f / static_cast<float>(cv::norm(up));
        const cv::Point2f offset = up * static_cast<float>(
            (camera.heightCm - markerCm) * std::tan(camera.tiltDeg * CV_PI / 180.0));
        const cv::Point2f nadir = aim[0] + offset * static_cast<float>(1.0 - k) - offset;
        const cv::Mat correction = (cv::Mat_<double>(3, 3) << k, 0, nadir.x * (1 - k),
                                                              0, k, nadir.y * (1 - k), 0, 0, 1);
        const cv::Mat atWood = correction.inv() * atBalls;

        double from = 0.0, to = 0.0;
        zone(camera.position, table, from, to);
        std::vector<double> cards;
        for (int id = 1; id <= 10; ++id)
        {
            const Marker marker = markerPlan(id);
            const double fromBaulk = marker.fromBlackEnd
                ? table.junctionLengthMm - marker.fromEndMm : marker.fromEndMm;
            cards.push_back(fromBaulk / 10.0 - cushion);
        }
        cv::Mat hsv;
        cv::cvtColor(photo, hsv, cv::COLOR_BGR2HSV);
        std::vector<cv::Point2f> edges[2];
        junctionPoints(hsv, clothHue(hsv), atWood, table, from, to, cards, edges);

        for (int side = 0; side < 2; ++side)
        {
            JunctionSide& result = side == 0 ? junction.yellow : junction.green;
            const double expected = side == 0 ? -cushion : width + cushion;
            std::vector<cv::Point2f> onTable;
            if (!edges[side].empty()) cv::perspectiveTransform(edges[side], onTable, atWood);
            std::map<int, std::vector<double>> parts; // troncons de 5 cm
            for (const auto& p : onTable)
            {
                parts[static_cast<int>(std::floor(p.x / 5.0))].push_back((p.y - expected) * 10.0);
                result.fromCm = result.seen ? std::min(result.fromCm, static_cast<double>(p.x)) : p.x;
                result.toCm = result.seen ? std::max(result.toCm, static_cast<double>(p.x)) : p.x;
                result.seen = true;
            }
            for (const auto& part : parts)
            {
                if (part.second.size() < 3) continue;
                const double away = std::abs(median(part.second));
                // Plus de 3 cm : ce n'est pas la jonction (linge, queue...).
                if (away > 30.0) result.hidden = true;
                else result.worstMm = std::max(result.worstMm, away);
            }
        }

        // Les deux jonctions redressees comme sur le plan (baulk a droite,
        // jaune en haut) : 1 mm = 1 px en long, 4 px en travers.
        const int length = cvRound((to - from) * 10.0), height = 240;
        junction.picture = cv::Mat(2 * height + 20, length, CV_8UC3, cv::Scalar(255, 255, 255));
        for (int side = 0; side < 2; ++side)
        {
            const double expected = side == 0 ? -cushion : width + cushion;
            const cv::Mat toTable = (cv::Mat_<double>(3, 3) << -0.1, 0, to, 0, 0.025, expected - 3.0, 0, 0, 1);
            cv::Mat strip;
            cv::warpPerspective(photo, strip, atWood.inv() * toTable, cv::Size(length, height),
                                cv::INTER_LINEAR | cv::WARP_INVERSE_MAP);
            cv::line(strip, cv::Point(0, height / 2), cv::Point(length, height / 2), cv::Scalar(0, 0, 255), 3);
            cv::putText(strip, side == 0 ? "cote jaune" : "cote vert", cv::Point(12, 34),
                        cv::FONT_HERSHEY_SIMPLEX, 1.1, cv::Scalar(0, 255, 255), 2);
            strip.copyTo(junction.picture(cv::Rect(0, side * (height + 20), length, height)));
        }
        return junction;
    }

    double largestDifferenceMm(const cv::Mat& first, const cv::Size& firstSize,
                               const cv::Mat& second, const cv::Size& secondSize,
                               const TableDimensions& table, int position)
    {
        if (first.empty() || second.empty()) return -1.0;
        const double limits[3][2] = { { 0, 124 }, { 110, 245 }, { 235, table.playingLengthCm() } };
        double worst = -1.0;
        for (int row = 0; row <= 40; ++row)
        {
            for (int column = 0; column <= 60; ++column)
            {
                const double u = column / 60.0, v = row / 40.0;
                std::vector<cv::Point2f> a, b;
                cv::perspectiveTransform(std::vector<cv::Point2f>{ { static_cast<float>(u * firstSize.width),
                                                                     static_cast<float>(v * firstSize.height) } }, a, first);
                cv::perspectiveTransform(std::vector<cv::Point2f>{ { static_cast<float>(u * secondSize.width),
                                                                     static_cast<float>(v * secondSize.height) } }, b, second);
                if (a[0].x < limits[position][0] || a[0].x > limits[position][1]
                    || a[0].y < 0 || a[0].y > table.playingWidthCm()) continue;
                worst = std::max(worst, cv::norm(a[0] - b[0]) * 10.0);
            }
        }
        return worst;
    }
}
