#include "TuningExercises.h"
#include "BallDetector.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace TuningExercises
{
namespace
{
    // Les 6 couleurs sur leurs points, deduits des cotes de la table.
    struct Spots
    {
        Target yellow, green, brown, blue, pink, black;

        explicit Spots(const TableDimensions& table)
        {
            const double length = table.playingLengthCm();
            const double middle = table.playingWidthCm() / 2.0;
            const double baulk = 73.7, radiusD = 29.2, blackFromEnd = 32.4;
            yellow = { "Jaune", baulk, middle - radiusD, "" };
            green = { "Verte", baulk, middle + radiusD, "" };
            brown = { "Marron", baulk, middle, "" };
            blue = { "Bleue", length / 2.0, middle, "" };
            pink = { "Rose", length * 0.75, middle, "" };
            black = { "Noire", length - blackFromEnd, middle, "" };
            for (Target* t : { &yellow, &green, &brown, &blue, &pink, &black }) t->onSpot = true;
        }

        std::vector<Target> all() const { return { yellow, green, brown, blue, pink, black }; }
    };

    const char* const kParade[] = { "Blanche", "Jaune", "Verte", "Marron", "Bleue", "Rose", "Noire", "Rouge" };
}

std::vector<Step> steps(const TableDimensions& table)
{
    const Spots spot(table);
    const double width = table.playingWidthCm();
    const double length = table.playingLengthCm();
    const double middle = width / 2.0;
    const std::vector<int> all = { 0, 1, 2 };
    std::vector<Step> list;

    std::vector<Target> home = spot.all();
    home.push_back({ "Blanche", 60, middle - 14, "" });
    home.push_back({ "Rouge", 200, 45, "" });
    list.push_back({ "Les couleurs a leur point",
        "Les 6 couleurs sur leurs points, la blanche dans le D et une rouge.",
        Kind::Positions, all, home, { { 7, 3 } } });

    const double lines[3] = { 60, 178, 300 };
    for (int camera = 0; camera < 3; ++camera)
    {
        Step step{ "Toutes les couleurs, zone " + std::to_string(camera + 1),
            "Une ligne de 8 billes en travers : blanche, jaune, verte, marron, bleue, rose, noire, rouge.",
            Kind::Positions, { camera }, {}, { { 0, 7 } } };
        for (int i = 0; i < 8; ++i) step.targets.push_back({ kParade[i], lines[camera], 18.0 + 20 * i, "" });
        list.push_back(step);
    }

    list.push_back({ "Les couleurs qui se ressemblent",
        "Les billes deux par deux, proches l'une de l'autre (environ 10 cm).", Kind::Positions, { 1 },
        { { "Blanche", 150, 40, "" }, { "Jaune", 150, 50, "" }, { "Rouge", 180, 40, "" },
          { "Marron", 180, 50, "" }, { "Rouge", 210, 40, "" }, { "Rose", 210, 50, "" },
          { "Verte", 165, 140, "" }, { "Noire", 200, 140, "" } }, { { 6, 7 } } });
    list.push_back({ "La rose a cote de la blanche",
        "La blanche et la rose proches l'une de l'autre (environ 10 cm).", Kind::Positions, { 1 },
        { { "Blanche", 178, 60, "" }, { "Rose", 178, 70, "" } }, { { 0, 1 } } });

    list.push_back({ "Distances, camera 1",
        "Jaune, verte et marron sur leurs points.",
        Kind::Positions, { 0 }, { spot.yellow, spot.brown, spot.green }, { { 0, 1 }, { 0, 2 } } });
    list.push_back({ "Distances, camera 2",
        "La bleue sur son point et deux rouges A et B.",
        Kind::Positions, { 1 }, { { "Rouge", 150, 45, "A" }, { "Rouge", 200, 45, "B" }, spot.blue },
        { { 0, 1 }, { 0, 2 } } });
    list.push_back({ "Distances, camera 3",
        "La rose et la noire sur leurs points.",
        Kind::Positions, { 2 }, { spot.pink, spot.black }, { { 0, 1 } } });

    list.push_back({ "Distances d'une camera a l'autre",
        "Les distances qui passent d'une camera a la voisine.", Kind::Positions, all,
        { spot.brown, spot.blue, spot.pink, { "Rouge", 60, 35, "C" }, { "Rouge", 200, 35, "D" },
          { "Rouge", 200, 145, "E" }, { "Rouge", 320, 145, "F" } },
        { { 0, 1 }, { 1, 2 }, { 3, 4 }, { 5, 6 } } });

    const double columns[3][3] = { { 25, 65, 105 }, { 145, 178, 211 }, { 250, 290, 330 } };
    for (int camera = 0; camera < 3; ++camera)
    {
        Step step{ "Neuf rouges, zone " + std::to_string(camera + 1),
            "9 rouges en 3 rangees, pour voir ou la mesure est moins juste.",
            Kind::Positions, { camera }, {}, { { 0, 8 } } };
        for (const double x : columns[camera])
            for (const double y : { 25.0, middle, width - 25.0 }) step.targets.push_back({ "Rouge", x, y, "" });
        step.targets.front().label = "A";
        step.targets.back().label = "B";
        list.push_back(step);
    }

    // Contre la bande : centre a un rayon de bille du bord.
    const double near = 2.6, far = width - 2.6;
    const double bands[3] = { 60, 150, 300 };
    for (int camera = 0; camera < 3; ++camera)
    {
        const double x = bands[camera];
        list.push_back({ "Contre la bande, zone " + std::to_string(camera + 1),
            "Deux rouges qui touchent la bande, une de chaque cote.", Kind::Positions, { camera },
            { { "Rouge", x, near, "A" }, { "Rouge", x, far, "B" } }, { { 0, 1 } } });
    }
    list.push_back({ "Pres des poches",
        "Une rouge devant trois poches : coin baulk, poche du milieu, coin noir.", Kind::Positions, all,
        { { "Rouge", 8, 8, "A" }, { "Rouge", length / 2.0, 9, "B" }, { "Rouge", length - 8, width - 8, "C" } },
        { { 0, 1 } } });

    const double seams[4][2] = { { 117, middle }, { 117, 30 }, { 240, middle }, { 240, 30 } };
    for (int i = 0; i < 4; ++i)
    {
        const int first = i < 2 ? 0 : 1;
        list.push_back({ "Raccord cameras " + std::to_string(first + 1) + " et " + std::to_string(first + 2)
                + (i % 2 == 0 ? ", au milieu" : ", cote jaune"),
            "La blanche seule, vue par les deux cameras. Ne la bougez pas entre les deux.",
            Kind::Seam, { first, first + 1 },
            { { "Blanche", seams[i][0], seams[i][1], "", first },
              { "Blanche", seams[i][0], seams[i][1], "", first + 1 } }, {} });
    }

    Step rack{ "Le paquet de rouges",
        "La rose et la noire sur leurs points, les 15 rouges en triangle derriere la rose.",
        Kind::Count, { 2 }, { spot.pink, spot.black }, { { 0, 1 } }, 15 };
    list.push_back(rack);
    list.push_back({ "Billes collees",
        "Deux rouges collees, trois rouges collees en ligne, et une rouge contre la noire.",
        Kind::Positions, { 0, 1, 2 },
        { { "Rouge", 100, 45, "" }, { "Rouge", 105.3, 45, "" }, { "Rouge", 150, 45, "" },
          { "Rouge", 155.3, 45, "" }, { "Rouge", 160.6, 45, "" }, spot.black,
          { "Rouge", spot.black.x - 5.3, middle, "A" } }, { { 6, 5 } } });

    list.push_back({ "La main et la queue",
        "Billes en place. Passez la main, le bras ou la queue au-dessus pendant la photo : "
        "aucune bille ne doit etre inventee.",
        Kind::Ghosts, { 0 }, { spot.yellow, spot.brown, spot.green }, {} });

    list.push_back({ "Rouges empochees",
        "Ouvrez la table en direct, cochez \"Compter les rouges empochees\". Empochez 4 rouges, puis "
        "une dans chaque poche, en vous ecartant entre les coups. Notez les deux nombres.",
        Kind::Potting, all, {}, {} });

    list.push_back({ "Avec une autre lumiere",
        "Comme au debut, mais a un autre moment (jour, soir, lampes seules).",
        Kind::Positions, all, home, { { 7, 3 } } });
    return list;
}

int cameraFor(const Step& step, const Target& target, const TableCapture& capture)
{
    if (target.camera >= 0) return target.camera;
    if (step.cameras.size() == 1) return step.cameras.front();
    const std::array<double, 4> limits = capture.zoneLimitsCm();
    return target.x <= limits[1] ? 0 : (target.x <= limits[2] ? 1 : 2);
}

std::vector<Found> detect(const TableCapture& capture, const TableDimensions& table,
                          const cv::Mat& photo, int position)
{
    std::vector<Found> found;
    if (photo.empty() || position < 0 || position > 2) return found;

    // Meme taille d'image que le comptage des rouges, pour lequel la
    // detection a ete reglee.
    const double length = table.playingLengthCm();
    const double scale = 1280.0 / length;
    cv::Mat frames[3];
    frames[position] = photo;
    const cv::Mat plan = capture.buildAvailableTableImage(frames, scale);
    if (plan.empty()) return found;

    for (const DetectedBall& ball : BallDetector().detectBallsCombined(plan, 8, 40))
    {
        found.push_back({ ball.colorName, length - ball.pixelPosition.x / scale, ball.pixelPosition.y / scale });
    }
    return found;
}

Evaluation evaluate(const std::vector<Target>& targets, const std::vector<Found>& found,
                    double spotToleranceCm, double looseToleranceCm)
{
    // (mauvaise couleur, ecart, bille demandee, bille vue)
    std::vector<std::tuple<int, double, size_t, size_t>> pairs;
    for (size_t t = 0; t < targets.size(); ++t)
    {
        for (size_t f = 0; f < found.size(); ++f)
        {
            const double distance = std::hypot(found[f].x - targets[t].x, found[f].y - targets[t].y);
            // Les billes de couleur sur leur point sont precises ; les autres
            // sont posees a peu pres comme sur le dessin.
            if (distance <= (targets[t].onSpot ? spotToleranceCm : looseToleranceCm))
            {
                pairs.emplace_back(found[f].color == targets[t].color ? 0 : 1, distance, t, f);
            }
        }
    }
    std::sort(pairs.begin(), pairs.end());

    Evaluation result;
    result.matches.resize(targets.size());
    std::vector<bool> used(found.size(), false);
    for (const auto& [wrong, distance, t, f] : pairs)
    {
        if (result.matches[t].seen || used[f]) continue;
        result.matches[t] = { true, found[f], distance };
        used[f] = true;
    }
    for (size_t f = 0; f < found.size(); ++f)
    {
        if (!used[f]) result.extras.push_back(found[f]);
    }
    return result;
}
}
