// Tests de l'attribution automatique des cameras a leur place au-dessus de
// la table (sans interface, sans camera physique). Lance par ctest.
#include "CameraRegistry.h"

#include <iostream>
#include <string>

using namespace CameraRegistry;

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

    DetectedCamera cam(int index, const std::string& id, bool table = true)
    {
        DetectedCamera camera;
        camera.openCvIndex = index;
        camera.uniqueId = id;
        camera.name = "camera " + id;
        camera.isTableCamera = table;
        return camera;
    }

    void testFirstCameraTakesPositionOne()
    {
        auto a = assignPositions({ cam(0, "elp-A"), cam(1, "facetime", false), cam(2, "iphone", false) }, {});
        check(a.openCvIndexByPosition[0] == 0, "premiere camera inconnue -> camera 1 (baulk)");
        check(a.openCvIndexByPosition[1] == -1 && a.openCvIndexByPosition[2] == -1, "autres places vides");
        check(a.changed, "attribution a sauvegarder");
        check(a.savedPositions.at("elp-A") == 0, "place memorisee");
    }

    void testWebcamsIgnored()
    {
        auto a = assignPositions({ cam(0, "facetime", false), cam(1, "iphone", false) }, {});
        check(a.openCvIndexByPosition[0] == -1, "webcam du Mac ignoree");
        check(!a.changed && a.savedPositions.empty(), "rien a memoriser");
    }

    void testKnownCamerasKeepTheirPlace()
    {
        std::map<std::string, int> saved{ { "elp-A", 1 }, { "elp-B", 2 }, { "elp-C", 0 } };
        // Ordre de detection different de la place physique.
        auto a = assignPositions({ cam(0, "elp-A"), cam(1, "elp-B"), cam(2, "elp-C") }, saved);
        check(a.openCvIndexByPosition[0] == 2, "camera C reste en place 1");
        check(a.openCvIndexByPosition[1] == 0, "camera A reste en place 2");
        check(a.openCvIndexByPosition[2] == 1, "camera B reste en place 3");
        check(!a.changed, "rien de nouveau");
    }

    void testIndexChangeDoesNotChangePlace()
    {
        std::map<std::string, int> saved{ { "elp-A", 1 } };
        auto a = assignPositions({ cam(0, "facetime", false), cam(3, "elp-A") }, saved);
        check(a.openCvIndexByPosition[1] == 3, "la camera est retrouvee meme si son index change");
    }

    void testNewCamerasFillFreePlacesInOrder()
    {
        std::map<std::string, int> saved{ { "elp-A", 1 } };
        auto a = assignPositions({ cam(0, "elp-A"), cam(1, "elp-B"), cam(2, "elp-C") }, saved);
        check(a.openCvIndexByPosition[1] == 0, "A garde le centre");
        check(a.openCvIndexByPosition[0] == 1, "B prend la place 1 (libre)");
        check(a.openCvIndexByPosition[2] == 2, "C prend la place 3 (libre)");
        check(a.changed, "nouvelles cameras memorisees");
    }

    void testFourthCameraGetsNothing()
    {
        auto a = assignPositions({ cam(0, "1"), cam(1, "2"), cam(2, "3"), cam(3, "4") }, {});
        check(a.openCvIndexByPosition[0] == 0 && a.openCvIndexByPosition[1] == 1 && a.openCvIndexByPosition[2] == 2,
              "3 premieres cameras placees");
        check(a.savedPositions.count("4") == 0, "la 4e camera n'a pas de place");
    }

    void testAbsentCameraKeepsPlaceWhileFreeOnesExist()
    {
        // B (place 2) est debranchee ; une nouvelle camera N arrive : elle prend
        // une place que personne ne detient (3), pas celle de B.
        std::map<std::string, int> saved{ { "elp-A", 0 }, { "elp-B", 1 } };
        auto a = assignPositions({ cam(0, "elp-A"), cam(1, "elp-N") }, saved);
        check(a.openCvIndexByPosition[2] == 1, "N prend la place non detenue");
        check(a.savedPositions.at("elp-B") == 1, "B garde sa place memorisee");
    }

    void testNewCameraStealsAbsentPlaceWhenNothingElse()
    {
        std::map<std::string, int> saved{ { "elp-A", 0 }, { "elp-B", 1 }, { "elp-C", 2 } };
        auto a = assignPositions({ cam(0, "elp-A"), cam(1, "elp-N") }, saved);
        check(a.openCvIndexByPosition[1] == 1, "N remplace B (absente) a la place 2");
        check(a.savedPositions.count("elp-B") == 0, "B perd sa place");
        check(a.savedPositions.at("elp-C") == 2, "C (absente) garde la sienne");
    }

    void testDuplicateSavedPositionIsResolved()
    {
        std::map<std::string, int> saved{ { "elp-A", 1 }, { "elp-B", 1 } };
        auto a = assignPositions({ cam(0, "elp-A"), cam(1, "elp-B") }, saved);
        check(a.openCvIndexByPosition[1] == 0, "A garde la place 2");
        check(a.openCvIndexByPosition[0] == 1, "B est replacee sur une place libre");
    }

    void testMoveToPositionSwaps()
    {
        std::map<std::string, int> saved{ { "elp-A", 0 }, { "elp-B", 1 }, { "elp-C", 2 } };
        auto moved = moveToPosition(saved, "elp-A", 2);
        check(moved.at("elp-A") == 2, "A passe en place 3");
        check(moved.at("elp-C") == 0, "C prend l'ancienne place de A");
        check(moved.at("elp-B") == 1, "B ne bouge pas");
    }

    void testMoveToPositionWithoutPreviousPlace()
    {
        std::map<std::string, int> saved{ { "elp-B", 1 } };
        auto moved = moveToPosition(saved, "elp-N", 1);
        check(moved.at("elp-N") == 1, "N prend la place 2");
        check(moved.count("elp-B") == 0, "B perd la sienne (N n'en avait pas)");
        check(moveToPosition(saved, "elp-N", 9) == saved, "position invalide ignoree");
    }

    void testLabels()
    {
        check(std::string(positionTitle(0)).find("baulk") != std::string::npos, "titre camera 1");
        check(std::string(positionTitle(1)).find("centre") != std::string::npos, "titre camera 2");
        check(std::string(positionTitle(2)).find("noire") != std::string::npos, "titre camera 3");
    }
}

int main()
{
    testFirstCameraTakesPositionOne();
    testWebcamsIgnored();
    testKnownCamerasKeepTheirPlace();
    testIndexChangeDoesNotChangePlace();
    testNewCamerasFillFreePlacesInOrder();
    testFourthCameraGetsNothing();
    testAbsentCameraKeepsPlaceWhileFreeOnesExist();
    testNewCameraStealsAbsentPlaceWhenNothingElse();
    testDuplicateSavedPositionIsResolved();
    testMoveToPositionSwaps();
    testMoveToPositionWithoutPreviousPlace();
    testLabels();

    std::cout << g_checks << " controles, " << g_failures << " echec(s)" << std::endl;
    return g_failures == 0 ? 0 : 1;
}
