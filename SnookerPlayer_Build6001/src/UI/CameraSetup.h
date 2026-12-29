#pragma once

#include "CameraRegistry.h"

#include <QString>
#include <array>

// =====================================================================
// CameraSetup
// ---------------------------------------------------------------------
// Pont entre CameraRegistry (logique pure) et l'application : liste les
// cameras branchees, leur attribue automatiquement leur place au-dessus de
// la table (camera 1 baulk / camera 2 centre / camera 3 noire), memorise
// cette attribution dans settings.ini (section [cameras]) et la rend aux
// ecrans qui en ont besoin (Parametres, mire, accueil, suivi camera).
//
// Une camera est reconnue par son port USB : on la rebranche au meme port,
// elle retrouve sa place. Une camera jamais vue prend la premiere place
// libre. La place peut etre changee a la main dans la mire.
//
// Sans identifiant stable (systemes autres que macOS pour l'instant) :
// retombe sur camera 1/2/3 = index 0/1/2, comme avant.
// =====================================================================
namespace CameraSetup
{
    struct Placement
    {
        int position = 0;       // 0, 1, 2 (= camera 1, 2, 3)
        bool present = false;
        int openCvIndex = -1;   // a donner a cv::VideoCapture
        QString uniqueId;
        QString deviceName;
    };

    using Placements = std::array<Placement, CameraRegistry::kPositionCount>;

    // Interroge le systeme et met a jour l'attribution memorisee.
    Placements placements();

    // Index OpenCV de la camera placee a `position` (-1 si aucune).
    int openCvIndexForPosition(int position);

    // Place de la camera ouverte avec cet index OpenCV (-1 si inconnue).
    int positionForOpenCvIndex(int openCvIndex);

    // Choix manuel (mire) : la camera `openCvIndex` va a `position`.
    void setPositionForOpenCvIndex(int openCvIndex, int position);

    int presentCount();

    // "Camera 1 - cote baulk" / "au-dessus des billes jaune, verte et marron".
    QString title(int position);
    QString where(int position);
}
