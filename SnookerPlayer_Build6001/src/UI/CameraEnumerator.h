#pragma once

#include "CameraRegistry.h"

#include <vector>

// =====================================================================
// CameraEnumerator
// ---------------------------------------------------------------------
// Liste les cameras branchees avec un identifiant STABLE (voir
// CameraRegistry). Implementation propre a chaque systeme :
//   - macOS : CameraEnumerator.mm (AVFoundation, uniqueID = port USB) ;
//   - autres : CameraEnumerator.cpp (non pris en charge pour l'instant :
//     isSupported() renvoie false et l'appelant retombe sur l'ancien
//     comportement, camera 1/2/3 = index 0/1/2).
// Sur macOS, openCvIndex est l'index que cv::VideoCapture donnera a la
// camera : OpenCV trie les cameras par uniqueID (voir cap_avfoundation_mac.mm),
// la liste ci-dessous applique le meme tri.
// =====================================================================
namespace CameraEnumerator
{
    bool isSupported();
    std::vector<CameraRegistry::DetectedCamera> list();
}
