#include "CameraEnumerator.h"

#import <AVFoundation/AVFoundation.h>

#include <algorithm>
#include <cctype>

namespace
{
    std::string lower(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    // Webcam du Mac, iPhone (Continuity Camera), etc. : pas des cameras de table.
    bool looksLikeTableCamera(const std::string& name, bool muxed)
    {
        if (muxed)
        {
            return false;
        }
        const std::string n = lower(name);
        for (const char* other : { "facetime", "iphone", "ipad", "continuity", "desk view",
                                   "studio display", "built-in", "integr", "obs ", "virtual" })
        {
            if (n.find(other) != std::string::npos)
            {
                return false;
            }
        }
        return true;
    }
}

namespace CameraEnumerator
{
    bool isSupported()
    {
        return true;
    }

    std::vector<CameraRegistry::DetectedCamera> list()
    {
        std::vector<CameraRegistry::DetectedCamera> cameras;
        @autoreleasepool
        {
            // Meme liste et meme tri qu'OpenCV (cap_avfoundation_mac.mm) pour que
            // l'index retourne ouvre bien cette camera.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            NSArray* video = [AVCaptureDevice devicesWithMediaType:AVMediaTypeVideo];
            NSArray* muxed = [AVCaptureDevice devicesWithMediaType:AVMediaTypeMuxed];
#pragma clang diagnostic pop
            NSArray* all = [video arrayByAddingObjectsFromArray:muxed];
            NSArray* sorted = [all sortedArrayUsingComparator:^NSComparisonResult(AVCaptureDevice* a, AVCaptureDevice* b) {
                return [a.uniqueID compare:b.uniqueID];
            }];

            int index = 0;
            for (AVCaptureDevice* device in sorted)
            {
                CameraRegistry::DetectedCamera camera;
                camera.openCvIndex = index++;
                camera.uniqueId = device.uniqueID.UTF8String ? device.uniqueID.UTF8String : "";
                camera.name = device.localizedName.UTF8String ? device.localizedName.UTF8String : "";
                camera.isTableCamera = looksLikeTableCamera(camera.name, [device hasMediaType:AVMediaTypeMuxed]);
                cameras.push_back(camera);
            }
        }
        return cameras;
    }
}
