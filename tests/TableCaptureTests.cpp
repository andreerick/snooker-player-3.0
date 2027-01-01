// Tests de l'assemblage des 3 cameras sur le plan de la table, avec des
// images fabriquees (aucune camera necessaire). Lance par ctest.
#include "TableCapture.h"
#include "BallDetector.h"
#include "RedPotCounter.h"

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

    std::filesystem::remove_all(folder);
    std::cout << g_checks - g_failures << "/" << g_checks << " verifications reussies" << std::endl;
    return g_failures == 0 ? 0 : 1;
}
