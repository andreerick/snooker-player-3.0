#pragma once

#include "TableCapture.h"
#include "TableDimensions.h"

#include <opencv2/core.hpp>
#include <string>
#include <vector>

// =====================================================================
// TuningExercises
// ---------------------------------------------------------------------
// Exercices de reglage (couleurs, distances, raccords, comptage) faits pas
// a pas a l'ecran : ce module decrit les etapes et compare ce que voit une
// camera avec les billes demandees. Sans Qt : testable sans camera.
//
// Positions en cm jusqu'au centre de la bille : x depuis le bord de la
// bande cote baulk, y depuis le bord de la bande cote jaune.
// =====================================================================
namespace TuningExercises
{
    struct Target
    {
        std::string color;   // noms de BallDetector : "Rouge", "Jaune"...
        double x = 0.0;
        double y = 0.0;
        std::string label;   // lettre affichee, ou vide
        int camera = -1;     // 0, 1, 2 ; -1 = la camera dont c'est la zone
        bool onSpot = false; // couleur posee sur son point
    };

    // Distance entre deux billes de l'etape, a comparer au metre.
    struct Distance
    {
        int first = 0;
        int second = 0;
    };

    enum class Kind
    {
        Positions, // chaque bille demandee doit etre vue, de la bonne couleur
        Seam,      // la meme bille vue par deux cameras : ecart entre elles
        Count,     // comme Positions, plus un paquet de rouges a compter
        Ghosts,    // une main ou la queue passe : aucune bille inventee
        Potting    // rouges empochees, avec la table en direct
    };

    struct Step
    {
        std::string title;
        std::string instructions;
        Kind kind = Kind::Positions;
        std::vector<int> cameras;      // places 0, 1, 2 necessaires
        std::vector<Target> targets;
        std::vector<Distance> distances;
        int reds = 0;                  // Count : rouges du paquet
    };

    std::vector<Step> steps(const TableDimensions& table);

    // Place de la camera chargee de cette bille dans cette etape.
    int cameraFor(const Step& step, const Target& target, const TableCapture& capture);

    struct Found
    {
        std::string color;
        double x = 0.0;
        double y = 0.0;
    };

    // Billes vues sur la photo d'une camera calibree.
    std::vector<Found> detect(const TableCapture& capture, const TableDimensions& table,
                              const cv::Mat& photo, int position);

    struct Match
    {
        bool seen = false;
        Found found;            // valable si seen
        double errorCm = 0.0;   // ecart avec la place demandee
    };

    struct Evaluation
    {
        std::vector<Match> matches; // un par bille demandee, meme ordre
        std::vector<Found> extras;  // billes vues que l'on n'attendait pas
    };

    // Associe chaque bille demandee a la bille vue la plus proche, en preferant
    // la bonne couleur. Une bille sur son point est cherchee de pres, les
    // autres plus loin : elles sont posees a peu pres comme sur le dessin, et
    // c'est la mesure au metre entre deux billes qui juge le logiciel.
    Evaluation evaluate(const std::vector<Target>& targets, const std::vector<Found>& found,
                        double spotToleranceCm = 10.0, double looseToleranceCm = 35.0);
}
