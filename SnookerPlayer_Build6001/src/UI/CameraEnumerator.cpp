#include "CameraEnumerator.h"

// Systemes autres que macOS : pas d'identifiant stable disponible pour
// l'instant. L'appelant (CameraSetup) retombe sur camera 1/2/3 = index 0/1/2.
namespace CameraEnumerator
{
    bool isSupported()
    {
        return false;
    }

    std::vector<CameraRegistry::DetectedCamera> list()
    {
        return {};
    }
}
