#pragma once

#include "TableDimensions.h"

#include <opencv2/core.hpp>
#include <string>
#include <vector>

// =====================================================================
// MarkerCalibration
// ---------------------------------------------------------------------
// Calibre une camera a partir d'UNE photo, des cotes du billard et des
// marqueurs ArUco poses selon le plan (distance de chaque marqueur a la
// jonction bande/bois du bout de la table, voir markerPlan()).
//
// En travers, rien n'est a mesurer : la position des marqueurs est
// ajustee pour que les jonctions bande/bois vues sur la photo tombent a
// leur place. Cela marche quel que soit le format des cartes. Le
// resultat est ensuite ramene a la hauteur du centre des billes.
// =====================================================================
namespace MarkerCalibration
{
    struct Marker
    {
        double fromEndMm = 0.0;   // distance a la jonction du bout de la table
        bool fromBlackEnd = false;
        bool yellowSide = true;
    };

    // Marqueurs 1 a 10.
    Marker markerPlan(int id);

    struct Camera
    {
        int position = 0;           // 0, 1, 2 (= camera 1, 2, 3)
        double heightCm = 120.0;    // au-dessus du tapis, saisie dans la mire
        double tiltDeg = 0.0;       // mire
        double markerHeightMm = 40; // dessus du bois au-dessus du tapis
    };

    struct Result
    {
        bool ok = false;
        std::string error;
        cv::Mat homography;         // pixels de la photo -> cm
        cv::Size imageSize;
        std::vector<int> markers;   // marqueurs utilises
        double acrossMm = 0.0;      // centre a centre en travers, calcule
    };

    Result calibrate(const cv::Mat& photo, const TableDimensions& table, const Camera& camera);

    // Controle apres calibrage : la jonction bande/bois vue sur la photo
    // tombe-t-elle a sa place, sur toute la zone de la camera et des deux
    // cotes ?
    struct JunctionSide
    {
        bool seen = false;
        bool hidden = false;        // un objet cache une partie du bord
        double worstMm = 0.0;       // plus grand ecart, par troncons de 5 cm
        double fromCm = 0.0, toCm = 0.0; // partie controlee, depuis le bord de bande baulk
    };
    struct Junction
    {
        JunctionSide yellow, green;
        cv::Mat picture;            // les deux jonctions redressees, ligne attendue en rouge
    };

    // `homography` : le reglage a controler, fait pour des images `imageSize`.
    Junction checkJunction(const cv::Mat& photo, const cv::Mat& homography, const cv::Size& imageSize,
                           const TableDimensions& table, const Camera& camera);

    // Plus grand ecart (mm) entre deux calibrations, sur la zone de la
    // camera. -1 si l'une des deux est vide.
    double largestDifferenceMm(const cv::Mat& first, const cv::Size& firstSize,
                               const cv::Mat& second, const cv::Size& secondSize,
                               const TableDimensions& table, int position);
}
