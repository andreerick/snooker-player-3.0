#pragma once

#include <array>
#include <map>
#include <string>
#include <vector>

// =====================================================================
// CameraRegistry
// ---------------------------------------------------------------------
// Logique PURE (sans Qt, sans OpenCV, sans camera physique) qui attribue
// chaque camera branchee a SA PLACE au-dessus de la table :
//   position 0 = camera 1, cote baulk (jaune / verte / marron)
//   position 1 = camera 2, centre (au-dessus de la bleue)
//   position 2 = camera 3, cote noire (rose / noire)
//
// Identification : les 3 cameras sont identiques (meme modele, meme
// numero de serie), seul l'identifiant systeme (sur macOS : AVCaptureDevice
// uniqueID, qui contient le port USB) les distingue. Une camera est donc
// reconnue par le PORT USB sur lequel elle est branchee : on la rebranche
// au meme port, elle retrouve sa place.
//
// Regles d'attribution (assignPositions) :
//   1. une camera deja connue (identifiant memorise) reprend sa place ;
//   2. une camera inconnue prend la premiere place libre, dans l'ordre de
//      detection : d'abord une place que personne ne detient, puis, a
//      defaut, la place d'une camera memorisee mais absente ;
//   3. au-dela de 3 cameras, les suivantes restent sans place ;
//   4. les cameras qui ne sont pas des cameras de table (webcam du Mac,
//      iPhone...) sont ignorees.
// =====================================================================
namespace CameraRegistry
{
    constexpr int kPositionCount = 3;

    struct DetectedCamera
    {
        int openCvIndex = -1;      // index a donner a cv::VideoCapture
        std::string uniqueId;      // identifiant stable (port USB)
        std::string name;          // nom affichable
        bool isTableCamera = true; // false : webcam integree, iPhone...
    };

    struct Assignment
    {
        // Pour chaque position : index OpenCV de la camera (-1 si aucune).
        std::array<int, kPositionCount> openCvIndexByPosition{ -1, -1, -1 };
        std::array<std::string, kPositionCount> uniqueIdByPosition;
        std::array<std::string, kPositionCount> nameByPosition;
        // Table identifiant -> position a memoriser (mise a jour).
        std::map<std::string, int> savedPositions;
        // true si de nouvelles cameras ont recu une place (a sauvegarder).
        bool changed = false;
    };

    Assignment assignPositions(const std::vector<DetectedCamera>& detected,
                               const std::map<std::string, int>& savedPositions);

    // Place la camera `uniqueId` sur la position `position` (choix manuel).
    // Si une autre camera tenait cette place, elle prend l'ancienne place de
    // celle-ci (echange) ou la perd si celle-ci n'en avait pas.
    std::map<std::string, int> moveToPosition(const std::map<std::string, int>& savedPositions,
                                              const std::string& uniqueId, int position);

    // Textes a afficher (numerotation 1, 2, 3 de l'utilisateur).
    const char* positionTitle(int position);       // "Camera 1 - cote baulk"
    const char* positionDescription(int position); // "au-dessus des billes jaune, verte et marron"
}
