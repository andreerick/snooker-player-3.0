// Tests de l'assemblage des 3 cameras sur le plan de la table, avec des
// images fabriquees (aucune camera necessaire). Lance par ctest.
#include "TableCapture.h"
#include "BallDetector.h"
#include "RedPotCounter.h"
#include "MarkerCalibration.h"
#include "TuningExercises.h"
#include <opencv2/objdetect/aruco_detector.hpp>

#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    int g_checks = 0;
    int g_failures = 0;

    void check(bool ok, const std::string& label)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::cout << "ECHEC : " << label << std::endl;
        }
    }

    constexpr double kScale = TableCapture::kPixelsPerCm;

    struct Ball { cv::Point2f cm; cv::Scalar color; std::string name; };

    // Billes placees dans les 3 zones et pres des 2 raccords (130 et 227 cm).
    const std::vector<Ball> kBalls = {
        { { 73.7f, 60.f }, { 0, 230, 230 }, "jaune, camera 1" },
        { { 128.f, 120.f }, { 40, 40, 220 }, "rouge, raccord 1-2" },
        { { 178.5f, 89.f }, { 230, 120, 30 }, "bleue, camera 2" },
        { { 229.f, 40.f }, { 40, 40, 220 }, "rouge, raccord 2-3" },
        { { 320.f, 89.f }, { 10, 10, 10 }, "noire, camera 3" },
    };

    // Camera fictive de 960x540 au-dessus de x = centerCm, baulk vers le haut
    // de l'image, legerement inclinee (trapeze).
    CameraCalibration fakeCamera(double centerCm)
    {
        const float x = static_cast<float>(centerCm);
        CameraCalibration calibration;
        calibration.calibrate(
            { { 0.f, 0.f }, { 960.f, 0.f }, { 960.f, 540.f }, { 0.f, 540.f } },
            { { x - 78.f, -48.f }, { x - 78.f, 226.f }, { x + 74.f, 218.f }, { x + 74.f, -40.f } });
        calibration.setImageSize({ 960, 540 });
        return calibration;
    }

    // Ce que la camera voit d'une table verte portant les billes ci-dessus.
    cv::Mat view(const CameraCalibration& calibration)
    {
        const double s = 4.0;
        cv::Mat table(static_cast<int>(178 * s), static_cast<int>(357 * s), CV_8UC3, cv::Scalar(60, 140, 50));
        for (const auto& ball : kBalls)
        {
            cv::circle(table, cv::Point(cvRound(ball.cm.x * s), cvRound(ball.cm.y * s)),
                       cvRound(2.625 * s), ball.color, cv::FILLED, cv::LINE_AA);
        }
        const cv::Mat tableToCm = (cv::Mat_<double>(3, 3) << 1 / s, 0, 0, 0, 1 / s, 0, 0, 0, 1);
        const cv::Mat tableToImage = calibration.homography().inv() * tableToCm;
        cv::Mat image;
        cv::warpPerspective(table, image, tableToImage, { 960, 540 });
        return image;
    }

    cv::Point onPlan(const cv::Point2f& cm)
    {
        return { cvRound((357.0 - cm.x) * kScale), cvRound(cm.y * kScale) };
    }

    bool looksLike(const cv::Mat& plan, const Ball& ball)
    {
        const cv::Vec3b p = plan.at<cv::Vec3b>(onPlan(ball.cm));
        for (int c = 0; c < 3; c++)
        {
            if (std::abs(p[c] - ball.color[c]) > 45) return false;
        }
        return true;
    }
}

int main()
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "snooker_table_capture_tests";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);

    const double centers[3] = { 62.0, 178.5, 295.0 };
    CameraCalibration cameras[3];
    cv::Mat images[3];
    for (int i = 0; i < 3; i++)
    {
        cameras[i] = fakeCamera(centers[i]);
        images[i] = view(cameras[i]);
    }

    // Sans calibration complete : collage, et les cameras manquantes sont nommees.
    TableCapture capture;
    cameras[2].saveToFile((folder / "camera_2.yml").string());
    check(!capture.loadCalibrations(folder.string()), "une seule calibration : incomplet");
    check(capture.uncalibratedCameras() == std::vector<int>({ 1, 2 }), "cameras 1 et 2 signalees");
    check(capture.buildFullTableImage(images[0], images[1], images[2]).rows == 540, "collage sans calibration");

    cameras[0].saveToFile((folder / "camera_0.yml").string());
    cameras[1].saveToFile((folder / "camera_1.yml").string());
    check(capture.loadCalibrations(folder.string()), "trois calibrations lues");

    const cv::Mat plan = capture.buildFullTableImage(images[0], images[1], images[2]);
    check(plan.cols == 3570 && plan.rows == 1780, "plan de 357 x 178 cm");
    for (const auto& ball : kBalls)
    {
        check(looksLike(plan, ball), ball.name + " a sa place");
    }

    // Aucun trou dans la surface de jeu.
    cv::Mat gray;
    cv::cvtColor(plan, gray, cv::COLOR_BGR2GRAY);
    cv::Mat holes = gray < 5;
    for (const auto& ball : kBalls) cv::circle(holes, onPlan(ball.cm), 40, 0, cv::FILLED);
    // (2 pixels de bord ecartes : interpolation de l'image fabriquee.)
    check(cv::countNonZero(holes(cv::Rect(2, 2, plan.cols - 4, plan.rows - 4))) == 0,
          "toute la table est couverte");

    // Le detecteur, a la taille d'analyse du jeu, retrouve chaque bille une fois.
    cv::Mat analysis;
    const double down = 1280.0 / plan.cols;
    cv::resize(plan, analysis, cv::Size(), down, down, cv::INTER_AREA);
    BallDetector detector;
    const std::vector<DetectedBall> found = detector.detectBallsCombined(analysis, 8, 40);
    for (const auto& ball : kBalls)
    {
        const cv::Point2f expected = cv::Point2f(onPlan(ball.cm)) * static_cast<float>(down);
        int near = 0;
        for (const auto& detected : found)
        {
            if (cv::norm(detected.pixelPosition - expected) < 8.0) ++near;
        }
        check(near == 1, ball.name + " detectee une fois (" + std::to_string(near) + ")");
    }

    // Vue en direct avec une seule camera branchee.
    const cv::Mat alone[3] = { images[0], cv::Mat(), cv::Mat() };
    const cv::Mat partial = capture.buildAvailableTableImage(alone, kScale);
    check(partial.size() == plan.size() && looksLike(partial, kBalls[0]), "camera 1 seule : sa bille a sa place");
    check(partial.at<cv::Vec3b>(onPlan(kBalls[4].cm)) == cv::Vec3b(0, 0, 0), "camera 1 seule : zone noire vide");
    const cv::Mat wide = capture.buildAvailableTableImage(alone, kScale, 15.0);
    const cv::Point margin(cvRound(15.0 * kScale), cvRound(15.0 * kScale));
    check(wide.cols == plan.cols + 2 * margin.x && wide.rows == plan.rows + 2 * margin.y, "bordure ajoutee");
    check(looksLike(wide(cv::Rect(margin, plan.size())), kBalls[0]), "bordure : la bille ne bouge pas");
    const cv::Mat none[3];
    check(capture.buildAvailableTableImage(none, kScale).empty(), "aucune camera : pas d'image");

    // Meme camera reglee sur une autre resolution : meme resultat.
    cv::Mat larger[3];
    for (int i = 0; i < 3; i++) cv::resize(images[i], larger[i], cv::Size(), 2.0, 2.0);
    const cv::Mat samePlan = capture.buildFullTableImage(larger[0], larger[1], larger[2]);
    for (const auto& ball : kBalls)
    {
        check(looksLike(samePlan, ball), ball.name + " a sa place en double resolution");
    }

    // Calibration a 2 marqueurs (camera 2) : pas d'image en miroir. Baulk en
    // haut de l'image, bord jaune a gauche.
    CameraCalibration two;
    two.calibrateFromTwoPoints({ 100.f, 500.f }, { 900.f, 500.f }, { 178.f, 0.f }, { 178.f, 178.f });
    check(cv::norm(two.imageToTable({ 500.f, 500.f }) - cv::Point2f(178.f, 89.f)) < 0.01, "2 marqueurs : milieu");
    check(two.imageToTable({ 500.f, 800.f }).x > 178.f, "2 marqueurs : le bas de l'image est cote noire");
    check(two.imageToTable({ 300.f, 500.f }).y < 89.f, "2 marqueurs : la gauche est cote jaune");

    // Cotes propres a chaque billard.
    TableDimensions table = TableDimensions::load(folder.string());
    check(table.playingLengthCm() == 357.0 && table.playingWidthCm() == 178.0, "sans table.yml : 357 x 178 cm");
    table.junctionLengthMm = 3663;
    check(table.save(folder.string()), "table.yml enregistre");
    check(TableDimensions::load(folder.string()).junctionLengthMm == 3663, "table.yml relu");
    capture.setTableDimensions(TableDimensions::load(folder.string()));
    check(capture.buildFullTableImage(images[0], images[1], images[2]).cols == 3573, "plan a la longueur mesuree");

    // Compte des rouges empochees.
    {
        RedPotCounter counter;
        double t = 0.0;
        const DetectedBall white{ "Blanche", { 600.f, 300.f }, 9.f };
        const DetectedBall red1{ "Rouge", { 300.f, 200.f }, 9.f };
        const DetectedBall red2{ "Rouge", { 900.f, 400.f }, 9.f };
        auto feed = [&](const std::vector<DetectedBall>& balls, bool person, int images) {
            for (int i = 0; i < images; ++i) counter.update(balls, person, t += 0.2);
        };
        feed({ white, red1, red2 }, false, 10);
        check(counter.potted() == 0 && counter.upToDate(), "compte : depart");
        feed({ white, red1 }, true, 10);
        check(counter.potted() == 0 && !counter.upToDate(), "compte : rien tant qu'un joueur est la");
        feed({ white, red1 }, false, 10);
        check(counter.potted() == 1, "compte : une rouge empochee");
        feed({ white }, false, 10);
        check(counter.potted() == 2, "compte : deux rouges empochees");
        feed({ white, red1 }, false, 10);
        check(counter.potted() == 1, "compte : rouge seulement masquee, corrigee");
        counter.rebase();
        feed({ white }, false, 10);
        check(counter.potted() == 1, "compte : camera perdue, total garde");
        counter.reset();
        check(counter.potted() == 0, "compte : remise a zero");

        cv::Mat cloth(637, 1280, CV_8UC3, cv::Scalar(70, 140, 20));
        cv::circle(cloth, { 400, 300 }, 9, cv::Scalar(40, 40, 220), cv::FILLED);
        BallDetector eyes;
        check(!eyes.personOnTable(cloth), "billes seules : personne");
        cv::rectangle(cloth, cv::Rect(700, 450, 30, 187), cv::Scalar(40, 30, 30), cv::FILLED);
        check(eyes.personOnTable(cloth), "bras qui depasse : joueur sur la table");
    }

    // Calibrage par marqueurs, sur une image fabriquee vue bien a plat.
    {
        TableDimensions dims;
        dims.junctionLengthMm = 3663;
        dims.junctionWidthMm = 1870;
        dims.cushionWidthMm = 48;
        // Camera 1 : 10 pixels par cm, x depuis la jonction baulk vers la
        // droite, y depuis la jonction jaune vers le bas.
        const double s = 10.0, left = 100.0, top = 150.0;
        cv::Mat photo(2170, 1600, CV_8UC3, cv::Scalar(60, 50, 60));
        cv::rectangle(photo, cv::Rect(cvRound(left), cvRound(top), 1500, 1870), cv::Scalar(70, 140, 20), cv::FILLED);
        const auto dictionary = cv::aruco::getPredefinedDictionary(cv::aruco::DICT_4X4_50);
        for (int id = 1; id <= 4; ++id)
        {
            const MarkerCalibration::Marker plan = MarkerCalibration::markerPlan(id);
            const cv::Point centre(cvRound(left + plan.fromEndMm), cvRound(plan.yellowSide ? top - 60 : top + 1870 + 60));
            cv::rectangle(photo, cv::Rect(centre.x - 45, centre.y - 45, 90, 90), cv::Scalar(255, 255, 255), cv::FILLED);
            cv::Mat marker, colour;
            cv::aruco::generateImageMarker(dictionary, id, 60, marker);
            cv::cvtColor(marker, colour, cv::COLOR_GRAY2BGR);
            colour.copyTo(photo(cv::Rect(centre.x - 30, centre.y - 30, 60, 60)));
        }
        MarkerCalibration::Camera camera;
        camera.markerHeightMm = 26.25; // a la hauteur des billes : pas de correction
        const MarkerCalibration::Result result = MarkerCalibration::calibrate(photo, dims, camera);
        check(result.ok && result.markers.size() == 4, "calibrage : 4 marqueurs");
        check(std::abs(result.acrossMm - (1870 + 120)) < 4.0, "calibrage : ecart en travers retrouve");
        if (result.ok)
        {
            std::vector<cv::Point2f> out;
            const cv::Point2f pixel(static_cast<float>(left + 10 * (4.8 + 60.0)), static_cast<float>(top + 10 * (4.8 + 90.0)));
            cv::perspectiveTransform(std::vector<cv::Point2f>{ pixel }, out, result.homography);
            check(cv::norm(out[0] - cv::Point2f(60.f, 90.f)) < 0.3, "calibrage : un point du tapis a 3 mm pres");
            check(MarkerCalibration::largestDifferenceMm(result.homography, photo.size(), result.homography,
                                                         photo.size(), dims, 0) == 0.0, "calibrage : difference nulle");
            const auto good = MarkerCalibration::checkJunction(photo, result.homography, photo.size(), dims, camera);
            check(good.yellow.seen && good.green.seen && good.yellow.worstMm <= 3.0 && good.green.worstMm <= 3.0,
                  "controle : jonctions a leur place");
            // Reglage decale de 12 mm en travers : le controle doit le voir.
            const cv::Mat shift = (cv::Mat_<double>(3, 3) << 1, 0, 0, 0, 1, 1.2, 0, 0, 1);
            const auto bad = MarkerCalibration::checkJunction(photo, shift * result.homography, photo.size(), dims, camera);
            check(bad.yellow.worstMm > 9.0 && bad.green.worstMm > 9.0, "controle : decalage de 12 mm vu");
        }
        check(!MarkerCalibration::calibrate(cv::Mat(1080, 1920, CV_8UC3, cv::Scalar(70, 140, 20)), dims, camera).ok,
              "calibrage : refuse sans marqueurs");
    }

    {
        using namespace TuningExercises;
        const TableDimensions table;
        bool inside = true;
        for (const Step& step : steps(table))
        {
            for (const Target& t : step.targets)
            {
                inside = inside && t.x > 0.0 && t.x < table.playingLengthCm()
                    && t.y > 0.0 && t.y < table.playingWidthCm();
            }
            for (const Distance& d : step.distances)
            {
                inside = inside && d.first < static_cast<int>(step.targets.size())
                    && d.second < static_cast<int>(step.targets.size());
            }
        }
        check(inside, "exercices : billes sur la table et distances valides");

        // Chaque exercice avec des billes a placer demande une mesure au metre,
        // entre deux billes que l'on ne peut pas confondre.
        bool measured = true, clear = true;
        for (const Step& step : steps(table))
        {
            if (step.kind != Kind::Positions && step.kind != Kind::Count) continue;
            measured = measured && !step.distances.empty();
            for (const Distance& d : step.distances)
            {
                for (const int index : { d.first, d.second })
                {
                    const Target& ball = step.targets[index];
                    int sameColor = 0;
                    for (const Target& other : step.targets) sameColor += other.color == ball.color;
                    clear = clear && (ball.onSpot || !ball.label.empty() || sameColor == 1);
                }
                clear = clear && d.first != d.second;
            }
        }
        check(measured, "exercices : une mesure au metre partout");
        check(clear, "exercices : billes a mesurer sans confusion possible");

        Target spotBlue{ "Bleue", 178, 89 };
        spotBlue.onSpot = true;
        const Evaluation rough = evaluate({ { "Blanche", 150, 40 }, spotBlue },
                                          { { "Blanche", 170, 55 }, { "Bleue", 178, 104 } });
        check(rough.matches[0].seen, "exercices : bille posee a peu pres reconnue");
        check(!rough.matches[1].seen, "exercices : couleur loin de son point signalee");

        const std::vector<Target> wanted = { { "Rouge", 100, 45 }, { "Rouge", 105.3, 45 }, { "Bleue", 178, 89 },
                                             { "Marron", 74, 89 } };
        const std::vector<Found> seen = { { "Rouge", 105.5, 45 }, { "Rouge", 99.8, 45 }, { "Rouge", 74.2, 89 },
                                          { "Noire", 20, 20 } };
        const Evaluation e = evaluate(wanted, seen);
        check(e.matches[0].seen && e.matches[0].found.x < 101 && e.matches[1].seen && e.matches[1].found.x > 104,
              "exercices : deux rouges collees bien associees");
        check(!e.matches[2].seen, "exercices : bille absente signalee");
        check(e.matches[3].seen && e.matches[3].found.color == "Rouge", "exercices : mauvaise couleur signalee");
        check(e.extras.size() == 1 && e.extras[0].color == "Noire", "exercices : bille en trop signalee");
    }

    // Rose tres eclairee (caméra 3, 2027-01-02 : ecart rouge-bleu de 74),
    // et un disque couleur de peau un peu moins clair, qui doit rester ignore.
    {
        cv::Mat cloth(360, 640, CV_8UC3);
        cv::Mat green;
        cv::cvtColor(cv::Mat(1, 1, CV_8UC3, cv::Scalar(72, 230, 150)), green, cv::COLOR_HSV2BGR);
        cloth.setTo(cv::Scalar(green.at<cv::Vec3b>(0, 0)[0], green.at<cv::Vec3b>(0, 0)[1],
                               green.at<cv::Vec3b>(0, 0)[2]));
        cv::circle(cloth, { 200, 180 }, 11, cv::Scalar(181, 190, 255), cv::FILLED);
        cv::circle(cloth, { 420, 180 }, 11, cv::Scalar(165, 175, 240), cv::FILLED);
        const std::vector<DetectedBall> balls = BallDetector().detectBallsCombined(cloth, 8, 40);
        check(balls.size() == 1 && balls[0].colorName == "Rose" && balls[0].pixelPosition.x < 300,
              "rose tres eclairee reconnue, peau ignoree");
    }

    std::filesystem::remove_all(folder);
    std::cout << g_checks - g_failures << "/" << g_checks << " verifications reussies" << std::endl;
    return g_failures == 0 ? 0 : 1;
}
