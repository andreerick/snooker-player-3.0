#include "CameraRegistry.h"

#include <algorithm>

namespace CameraRegistry
{
    namespace
    {
        bool validPosition(int position)
        {
            return position >= 0 && position < kPositionCount;
        }
    }

    Assignment assignPositions(const std::vector<DetectedCamera>& detected,
                               const std::map<std::string, int>& savedPositions)
    {
        Assignment result;
        result.savedPositions = savedPositions;

        // Cameras de table, dans l'ordre de detection (index croissant).
        std::vector<const DetectedCamera*> candidates;
        for (const DetectedCamera& camera : detected)
        {
            if (camera.isTableCamera)
            {
                candidates.push_back(&camera);
            }
        }
        std::stable_sort(candidates.begin(), candidates.end(),
                         [](const DetectedCamera* a, const DetectedCamera* b) {
                             return a->openCvIndex < b->openCvIndex;
                         });

        std::array<bool, kPositionCount> taken{ false, false, false };
        std::vector<const DetectedCamera*> unknown;

        auto place = [&](const DetectedCamera& camera, int position) {
            taken[position] = true;
            result.openCvIndexByPosition[position] = camera.openCvIndex;
            result.uniqueIdByPosition[position] = camera.uniqueId;
            result.nameByPosition[position] = camera.name;
        };

        // 1. Cameras connues : elles reprennent leur place.
        for (const DetectedCamera* camera : candidates)
        {
            auto saved = result.savedPositions.find(camera->uniqueId);
            if (saved != result.savedPositions.end() && validPosition(saved->second)
                && !taken[saved->second])
            {
                place(*camera, saved->second);
            }
            else
            {
                unknown.push_back(camera);
            }
        }

        // Places memorisees pour une camera actuellement absente.
        std::array<bool, kPositionCount> heldByAbsent{ false, false, false };
        for (const auto& entry : result.savedPositions)
        {
            if (!validPosition(entry.second))
            {
                continue;
            }
            const bool present = std::any_of(candidates.begin(), candidates.end(),
                [&](const DetectedCamera* c) { return c->uniqueId == entry.first; });
            if (!present)
            {
                heldByAbsent[entry.second] = true;
            }
        }

        // 2. Cameras inconnues : premiere place libre, de preference une place
        //    que personne ne detient, sinon celle d'une camera absente.
        for (const DetectedCamera* camera : unknown)
        {
            int chosen = -1;
            for (int pass = 0; pass < 2 && chosen < 0; ++pass)
            {
                for (int position = 0; position < kPositionCount; ++position)
                {
                    if (taken[position])
                    {
                        continue;
                    }
                    if (pass == 0 && heldByAbsent[position])
                    {
                        continue;
                    }
                    chosen = position;
                    break;
                }
            }
            if (chosen < 0)
            {
                continue; // plus de place : camera en trop
            }

            // La camera absente qui tenait cette place la perd.
            for (auto it = result.savedPositions.begin(); it != result.savedPositions.end();)
            {
                if (it->second == chosen && it->first != camera->uniqueId)
                {
                    it = result.savedPositions.erase(it);
                }
                else
                {
                    ++it;
                }
            }
            heldByAbsent[chosen] = false;
            result.savedPositions[camera->uniqueId] = chosen;
            result.changed = true;
            place(*camera, chosen);
        }

        return result;
    }

    std::map<std::string, int> moveToPosition(const std::map<std::string, int>& savedPositions,
                                              const std::string& uniqueId, int position)
    {
        std::map<std::string, int> result = savedPositions;
        if (!validPosition(position))
        {
            return result;
        }

        int previous = -1;
        auto self = result.find(uniqueId);
        if (self != result.end())
        {
            previous = self->second;
        }

        for (auto& entry : result)
        {
            if (entry.first != uniqueId && entry.second == position)
            {
                entry.second = previous; // echange (ou -1 : perd sa place)
            }
        }
        for (auto it = result.begin(); it != result.end();)
        {
            it = (!validPosition(it->second)) ? result.erase(it) : std::next(it);
        }
        result[uniqueId] = position;
        return result;
    }

    const char* positionTitle(int position)
    {
        switch (position)
        {
        case 0: return "Camera 1 - cote baulk";
        case 1: return "Camera 2 - centre";
        case 2: return "Camera 3 - cote noire";
        default: return "Camera ?";
        }
    }

    const char* positionDescription(int position)
    {
        switch (position)
        {
        case 0: return "au-dessus des billes jaune, verte et marron";
        case 1: return "au-dessus de la bille bleue, au centre de la table";
        case 2: return "au-dessus des billes rose et noire";
        default: return "";
        }
    }
}
