#include "BallDetector.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <set>

// =====================================================================
// Plages HSV de depart pour chaque bille.
// OpenCV utilise H:0-179, S:0-255, V:0-255 (attention, H va jusqu'a
// 179 et pas 360 comme dans d'autres logiciels).
//
// !!! CES VALEURS SONT DES POINTS DE DEPART, PAS DES VALEURS FINALES !!!
// Elles devront etre affinees avec de vraies photos de la table une
// fois les cameras branchees, car l'eclairage change tout.
// =====================================================================
BallDetector::BallDetector()
{
    m_colorRanges.push_back({ "Rouge",  cv::Scalar(0,   150, 100), cv::Scalar(8,   255, 255) });
    m_colorRanges.push_back({ "Jaune",  cv::Scalar(20,  100, 100), cv::Scalar(35,  255, 255) });
    m_colorRanges.push_back({ "Verte",  cv::Scalar(45,  60,  60),  cv::Scalar(75,  255, 255) });
    m_colorRanges.push_back({ "Marron", cv::Scalar(9,   100, 80),  cv::Scalar(18,  220, 160) });
    m_colorRanges.push_back({ "Bleue",  cv::Scalar(100, 100, 60),  cv::Scalar(125, 255, 255) });
    m_colorRanges.push_back({ "Rose",   cv::Scalar(140, 50,  150), cv::Scalar(170, 180, 255) });
    m_colorRanges.push_back({ "Noire",  cv::Scalar(0,   0,   0),   cv::Scalar(179, 255, 40) });
    m_colorRanges.push_back({ "Blanche",cv::Scalar(0,   0,   180), cv::Scalar(179, 60,  255) });
}

void BallDetector::setColorRange(
    const std::string& colorName,
    cv::Scalar hsvLow,
    cv::Scalar hsvHigh
)
{
    for (auto& range : m_colorRanges)
    {
        if (range.name == colorName)
        {
            range.low = hsvLow;
            range.high = hsvHigh;
            return;
        }
    }
    std::cout << "Couleur inconnue : " << colorName << std::endl;
}

cv::Mat BallDetector::getColorMask(const cv::Mat& frame, const std::string& colorName) const
{
    cv::Mat hsv;
    cv::cvtColor(frame, hsv, cv::COLOR_BGR2HSV);

    for (const auto& range : m_colorRanges)
    {
        if (range.name == colorName)
        {
            cv::Mat mask;
            cv::inRange(hsv, range.low, range.high, mask);
            return mask;
        }
    }

    std::cout << "Couleur inconnue : " << colorName << std::endl;
    return cv::Mat();
}

std::vector<DetectedBall> BallDetector::detectForColor(
    const cv::Mat& hsvFrame,
    const ColorRange& range,
    int minRadius,
    int maxRadius
) const
{
    std::vector<DetectedBall> results;

    cv::Mat mask;
    cv::inRange(hsvFrame, range.low, range.high, mask);

    // Nettoyage du masque : enleve le bruit (petits points isoles)
    // et comble les petits trous dans les zones detectees.
    cv::erode(mask, mask, cv::Mat(), cv::Point(-1, -1), 2);
    cv::dilate(mask, mask, cv::Mat(), cv::Point(-1, -1), 2);

    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    for (const auto& contour : contours)
    {
        cv::Point2f center;
        float radius;
        cv::minEnclosingCircle(contour, center, radius);

        if (radius < minRadius || radius > maxRadius)
        {
            continue; // trop petit (bruit) ou trop gros (pas une bille)
        }

        // Verifie que le contour est bien "rond" (une bille est un cercle,
        // pas une forme allongee ou irreguliere comme un reflet).
        double area = cv::contourArea(contour);
        double circleArea = CV_PI * radius * radius;
        double circularity = area / circleArea;

        if (circularity < 0.7)
        {
            continue; // forme trop irreguliere pour etre une bille
        }

        DetectedBall ball;
        ball.colorName = range.name;
        ball.pixelPosition = center;
        ball.radius = radius;
        results.push_back(ball);
    }

    return results;
}

std::string BallDetector::classifyColorAtPoint(const cv::Vec3b& hsvPixel) const
{
    int h = hsvPixel[0];
    int s = hsvPixel[1];
    int v = hsvPixel[2];

    for (const auto& range : m_colorRanges)
    {
        bool hOk = (h >= range.low[0] && h <= range.high[0]);
        bool sOk = (s >= range.low[1] && s <= range.high[1]);
        bool vOk = (v >= range.low[2] && v <= range.high[2]);
        if (hOk && sOk && vOk)
        {
            return range.name;
        }
    }
    return "Inconnue";
}

std::vector<DetectedBall> BallDetector::detectBallsByShape(
    const cv::Mat& frame,
    int minRadius,
    int maxRadius
) const
{
    std::vector<DetectedBall> results;

    if (frame.empty())
    {
        std::cout << "Image vide, impossible de detecter les billes." << std::endl;
        return results;
    }

    cv::Mat gray;
    cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
    cv::medianBlur(gray, gray, 5);

    std::vector<cv::Vec3f> circles;
    cv::HoughCircles(
        gray, circles, cv::HOUGH_GRADIENT,
        1.2,            // dp
        15,             // distance minimale entre deux centres
        40,             // param1 : seuil haut de Canny (interne a Hough)
        20,             // param2 : seuil d'accumulateur (plus bas = plus permissif)
        minRadius,
        maxRadius
    );

    cv::Mat hsv;
    cv::cvtColor(frame, hsv, cv::COLOR_BGR2HSV);

    for (const auto& c : circles)
    {
        int x = static_cast<int>(std::round(c[0]));
        int y = static_cast<int>(std::round(c[1]));
        float radius = c[2];

        if (x < 0 || y < 0 || x >= hsv.cols || y >= hsv.rows)
        {
            continue;
        }

        cv::Vec3b pixel = hsv.at<cv::Vec3b>(y, x);
        std::string colorName = classifyColorAtPoint(pixel);

        DetectedBall ball;
        ball.colorName = colorName;
        ball.pixelPosition = cv::Point2f(static_cast<float>(x), static_cast<float>(y));
        ball.radius = radius;
        results.push_back(ball);
    }

    return results;
}

std::vector<DetectedBall> BallDetector::detectBalls(
    const cv::Mat& frame,
    int minRadius,
    int maxRadius
) const
{
    std::vector<DetectedBall> allBalls;

    if (frame.empty())
    {
        std::cout << "Image vide, impossible de detecter les billes." << std::endl;
        return allBalls;
    }

    cv::Mat hsv;
    cv::cvtColor(frame, hsv, cv::COLOR_BGR2HSV);

    // Un peu de flou pour reduire le bruit avant la detection de couleur.
    cv::GaussianBlur(hsv, hsv, cv::Size(5, 5), 0);

    for (const auto& range : m_colorRanges)
    {
        std::vector<DetectedBall> found = detectForColor(hsv, range, minRadius, maxRadius);
        allBalls.insert(allBalls.end(), found.begin(), found.end());
    }

    return allBalls;
}

// =====================================================================
// Detection sur un vrai tapis : tout ce qui n'a pas la couleur du tapis
// est candidat, puis la couleur est jugee sur la bille entiere (un pixel
// unique tombe souvent sur un reflet). Seuils releves sur la table avec
// les cameras ELP (2027-01-01) : tapis H 69-76, verte H 84, bleue H 99,
// marron H 10, rouge H 174, rose presque blanche.
// =====================================================================
namespace
{
    // Teinte dominante du tapis, ou -1 si l'image n'est pas surtout du tapis.
    int clothHue(const cv::Mat& hsv)
    {
        int histogram[180] = {};
        int total = 0;
        for (int y = 0; y < hsv.rows; y += 4)
        {
            for (int x = 0; x < hsv.cols; x += 4)
            {
                const cv::Vec3b p = hsv.at<cv::Vec3b>(y, x);
                if (p[2] < 10) continue; // zone sans image
                ++total;
                if (p[1] >= 110 && p[2] >= 40) ++histogram[p[0]];
            }
        }
        const int best = static_cast<int>(std::max_element(histogram, histogram + 180) - histogram);
        int near = 0;
        for (int h = best - 6; h <= best + 6; ++h) near += histogram[(h + 180) % 180];
        return (total > 0 && near > total * 0.4) ? best : -1;
    }

    std::string pixelColor(const cv::Vec3b& p)
    {
        const int h = p[0], s = p[1], v = p[2];
        if (v < 60) return "Noire";
        if (s < 90) return "";
        if (h >= 165 || h <= 5) return "Rouge";
        if (h <= 19) return (v >= 215 && h <= 7) ? "Rouge" : "Marron";
        if (h <= 40) return "Jaune";
        if (h >= 77 && h < 94) return "Verte";
        if (h >= 94 && h <= 130) return "Bleue";
        return "";
    }

    // Couleur d'un disque ; "Inconnue" si elle n'est pas nette (main, poche...).
    std::string discColor(const cv::Mat& bgr, const cv::Mat& hsv, cv::Point2f center, float radius)
    {
        std::vector<int> saturation, value;
        std::map<std::string, int> votes;
        int red = 0, blue = 0, count = 0;
        const float r = radius * 0.8f;
        for (int y = cvFloor(center.y - r); y <= cvCeil(center.y + r); ++y)
        {
            for (int x = cvFloor(center.x - r); x <= cvCeil(center.x + r); ++x)
            {
                if (x < 0 || y < 0 || x >= hsv.cols || y >= hsv.rows) continue;
                if (std::hypot(x - center.x, y - center.y) > r) continue;
                const cv::Vec3b p = hsv.at<cv::Vec3b>(y, x);
                saturation.push_back(p[1]);
                value.push_back(p[2]);
                blue += bgr.at<cv::Vec3b>(y, x)[0];
                red += bgr.at<cv::Vec3b>(y, x)[2];
                ++votes[pixelColor(p)];
                ++count;
            }
        }
        if (count == 0) return "Inconnue";
        std::sort(saturation.begin(), saturation.end());
        std::sort(value.begin(), value.end());

        // Bille pale : blanche, ou rose (a peine plus rouge que bleue).
        if (saturation[count / 2] < 80 && value[count / 2] > 190)
        {
            if ((red - blue) / count < 18) return "Blanche";
            // Rose tres eclairee (camera 3) : ecart plus fort, mais image au blanc maximum.
            const int reddish = value[count / 2] >= 250 ? 95 : 70;
            if (value[count / 2] >= 235 && (red - blue) / count <= reddish) return "Rose";
            return "Inconnue"; // peau
        }

        std::string best = "Inconnue";
        int bestVotes = 0;
        for (const auto& vote : votes)
        {
            if (!vote.first.empty() && vote.second > bestVotes)
            {
                best = vote.first;
                bestVotes = vote.second;
            }
        }
        return bestVotes > count * 0.55 ? best : "Inconnue";
    }

    // Bras, main ou objet qui depasse du tapis : grand, relie au bord, et pas
    // un paquet de rouges. Rien n'y est cherche, sinon la main devient la
    // rose et la manche la noire.
    bool comesFromOutside(const cv::Mat& hsv, const cv::Mat& outside,
                          const std::vector<cv::Point>& contour, int minRadius)
    {
        const double ball = CV_PI * 1.44 * minRadius * minRadius;
        if (cv::contourArea(contour) < 3.0 * ball) return false;

        cv::Mat shape = cv::Mat::zeros(hsv.size(), CV_8U);
        cv::drawContours(shape, std::vector<std::vector<cv::Point>>{ contour }, 0, cv::Scalar(255), cv::FILLED);
        if (cv::countNonZero(shape & outside) == 0) return false;

        const cv::Rect box = cv::boundingRect(contour);
        int red = 0, total = 0;
        for (int y = box.y; y < box.y + box.height; ++y)
        {
            for (int x = box.x; x < box.x + box.width; ++x)
            {
                if (!shape.at<uchar>(y, x)) continue;
                ++total;
                if (pixelColor(hsv.at<cv::Vec3b>(y, x)) == "Rouge") ++red;
            }
        }
        return red < total / 2;
    }

    std::vector<DetectedBall> detectOnCloth(
        const cv::Mat& bgr, const cv::Mat& hsv, int cloth, int minRadius, int maxRadius)
    {
        cv::Mat clothMask;
        cv::inRange(hsv, cv::Scalar(cloth - 7, 110, 40), cv::Scalar(cloth + 7, 255, 255), clothMask);
        cv::Mat noImage;
        cv::inRange(bgr, cv::Scalar(0, 0, 0), cv::Scalar(0, 0, 0), noImage);
        cv::Mat mask = ~(clothMask | noImage);
        const int thin = std::max(3, (minRadius - 1) | 1);
        cv::morphologyEx(mask, mask, cv::MORPH_OPEN,
                         cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(thin, thin)));
        cv::Mat outside;
        cv::dilate(noImage, outside, cv::Mat(), cv::Point(-1, -1), 3);
        cv::rectangle(outside, cv::Rect(0, 0, outside.cols, outside.rows), cv::Scalar(255), 5);

        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_NONE);

        std::vector<DetectedBall> balls;
        std::vector<float> radii;
        std::vector<cv::Rect> clusters;
        const float smallest = minRadius * 0.8f;
        for (const auto& contour : contours)
        {
            cv::Point2f center;
            float radius = 0.f;
            cv::minEnclosingCircle(contour, center, radius);
            if (radius < smallest) continue;

            const double fill = cv::contourArea(contour) / (CV_PI * radius * radius);
            if (radius <= std::min(maxRadius, 2 * minRadius) && fill >= 0.65)
            {
                const cv::Moments m = cv::moments(contour);
                if (m.m00 > 0) center = cv::Point2f(float(m.m10 / m.m00), float(m.m01 / m.m00));
                const std::string color = discColor(bgr, hsv, center, radius);
                if (color != "Inconnue")
                {
                    balls.push_back({ color, center, radius });
                    radii.push_back(radius);
                }
            }
            else if (!comesFromOutside(hsv, outside, contour, minRadius))
            {
                clusters.push_back(cv::boundingRect(contour));
            }
        }

        // Billes qui se touchent (paquet de rouges) : cercles un par un.
        std::sort(radii.begin(), radii.end());
        const float typical = radii.empty() ? minRadius * 1.2f : radii[radii.size() / 2];
        cv::Mat gray;
        cv::cvtColor(bgr, gray, cv::COLOR_BGR2GRAY);
        cv::GaussianBlur(gray, gray, cv::Size(3, 3), 0);
        for (const cv::Rect& box : clusters)
        {
            const int pad = cvRound(typical);
            const cv::Rect roi = cv::Rect(box.x - pad, box.y - pad, box.width + 2 * pad, box.height + 2 * pad)
                                 & cv::Rect(0, 0, gray.cols, gray.rows);
            std::vector<cv::Vec3f> circles;
            cv::HoughCircles(gray(roi), circles, cv::HOUGH_GRADIENT, 1.0, typical * 1.6,
                             60, 9, cvRound(typical * 0.8f), cvRound(typical * 1.2f));
            for (const auto& c : circles)
            {
                const cv::Point2f center(c[0] + roi.x, c[1] + roi.y);
                if (!mask.at<uchar>(cvRound(center.y), cvRound(center.x))) continue;
                const std::string color = discColor(bgr, hsv, center, typical);
                if (color != "Inconnue") balls.push_back({ color, center, typical });
            }

            // Rouge oubliee par les cercles : ce qu'il reste du paquet une
            // fois les billes trouvees effacees.
            cv::Mat rest = mask(roi).clone();
            for (const auto& ball : balls)
            {
                cv::circle(rest, cv::Point(cvRound(ball.pixelPosition.x) - roi.x, cvRound(ball.pixelPosition.y) - roi.y),
                           cvRound(ball.radius * 1.05f), cv::Scalar(0), cv::FILLED);
            }
            cv::morphologyEx(rest, rest, cv::MORPH_OPEN,
                             cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));
            std::vector<std::vector<cv::Point>> leftovers;
            cv::findContours(rest, leftovers, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_NONE);
            for (const auto& contour : leftovers)
            {
                const double area = cv::contourArea(contour);
                if (area < 0.45 * CV_PI * typical * typical || area > 1.5 * CV_PI * typical * typical) continue;
                const cv::Moments m = cv::moments(contour);
                const cv::Point2f center(float(m.m10 / m.m00) + roi.x, float(m.m01 / m.m00) + roi.y);
                if (discColor(bgr, hsv, center, typical * 0.8f) == "Rouge")
                {
                    balls.push_back({ "Rouge", center, typical });
                }
            }
        }

        // Une seule bille par couleur, sauf les rouges : la plus ronde (la
        // premiere trouvee parmi les billes isolees) est gardee.
        std::set<std::string> seen;
        std::vector<DetectedBall> unique;
        for (const auto& ball : balls)
        {
            if (ball.colorName != "Rouge" && !seen.insert(ball.colorName).second) continue;
            unique.push_back(ball);
        }
        return unique;
    }
}

std::vector<DetectedBall> BallDetector::detectBallsCombined(
    const cv::Mat& frame,
    int minRadius,
    int maxRadius
) const
{
    if (!frame.empty())
    {
        cv::Mat hsv;
        cv::cvtColor(frame, hsv, cv::COLOR_BGR2HSV);
        const int cloth = clothHue(hsv);
        if (cloth >= 0)
        {
            return detectOnCloth(frame, hsv, cloth, minRadius, maxRadius);
        }
    }

    // Pas de tapis reconnu : ancienne methode, par plages de couleur.
    std::vector<DetectedBall> combined = detectBalls(frame, minRadius, maxRadius);

    std::set<std::string> foundColors;
    for (const auto& ball : combined)
    {
        foundColors.insert(ball.colorName);
    }

    // Filet de securite par la forme, uniquement pour les couleurs
    // UNIQUES (une seule bille sur la table) qu'aucune bille couleur
    // n'a trouvees. On exclut "Rouge" expres : il y a jusqu'a 15 rouges
    // en meme temps, la teinte est deja tres fiable pour cette couleur,
    // et ajouter un filet par forme ici creerait des doublons difficiles
    // a demeler entre plusieurs rouges proches.
    std::vector<DetectedBall> byShape = detectBallsByShape(frame, minRadius, maxRadius);
    for (const auto& ball : byShape)
    {
        if (ball.colorName == "Rouge" || ball.colorName == "Inconnue")
        {
            continue;
        }
        if (foundColors.count(ball.colorName))
        {
            continue;
        }

        combined.push_back(ball);
        foundColors.insert(ball.colorName);
    }

    return combined;
}
bool BallDetector::personOnTable(const cv::Mat& frame) const
{
    if (frame.empty()) return false;
    cv::Mat hsv;
    cv::cvtColor(frame, hsv, cv::COLOR_BGR2HSV);
    const int hue = clothHue(hsv);
    if (hue < 0) return true; // le tapis est surtout cache

    cv::Mat cloth, outside;
    cv::inRange(hsv, cv::Scalar(hue - 11, 100, 30), cv::Scalar(hue + 11, 255, 255), cloth);
    cv::inRange(frame, cv::Scalar(0, 0, 0), cv::Scalar(0, 0, 0), outside);
    cv::Mat other = ~(cloth | outside);
    cv::morphologyEx(other, other, cv::MORPH_OPEN,
                     cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3)));
    cv::dilate(outside, outside, cv::Mat(), cv::Point(-1, -1), 4);
    cv::rectangle(outside, cv::Rect(0, 0, outside.cols, outside.rows), cv::Scalar(255), 12);

    std::vector<std::vector<cv::Point>> shapes;
    cv::findContours(other, shapes, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_NONE);
    const int longest = cvRound(frame.cols * 0.07); // environ 25 cm sur la table
    for (const auto& shape : shapes)
    {
        const cv::Rect box = cv::boundingRect(shape);
        if (std::max(box.width, box.height) < longest) continue;
        for (const auto& point : shape)
        {
            if (outside.at<uchar>(point)) return true;
        }
    }
    return false;
}
