#include "CameraSetup.h"
#include "CameraEnumerator.h"

#include <QCoreApplication>
#include <QSettings>
#include <QStringList>

#include <opencv2/videoio.hpp>

#include <map>
#include <string>

namespace
{
    QString settingsFilePath()
    {
        return QCoreApplication::applicationDirPath() + "/settings.ini";
    }

    QString keyFor(const std::string& uniqueId)
    {
        // QSettings separe les groupes par "/" : on l'evite dans la cle.
        return "cameras/place_" + QString::fromStdString(uniqueId).replace('/', '_');
    }

    std::map<std::string, int> loadSaved(QSettings& settings, const std::vector<CameraRegistry::DetectedCamera>& detected)
    {
        std::map<std::string, int> saved;
        for (const QString& key : settings.allKeys())
        {
            if (!key.startsWith("cameras/place_"))
            {
                continue;
            }
            const int position = settings.value(key, -1).toInt();
            const QString id = key.mid(QString("cameras/place_").size());
            saved[id.toStdString()] = position;
        }
        // Les identifiants contenant "/" ont ete ecrits avec "_" : on garde la
        // correspondance pour les cameras actuellement detectees.
        for (const auto& camera : detected)
        {
            const QString fixed = QString::fromStdString(camera.uniqueId).replace('/', '_');
            auto it = saved.find(fixed.toStdString());
            if (fixed.toStdString() != camera.uniqueId && it != saved.end())
            {
                saved[camera.uniqueId] = it->second;
                saved.erase(it);
            }
        }
        return saved;
    }

    void writeSaved(QSettings& settings, const std::map<std::string, int>& saved)
    {
        for (const QString& key : settings.allKeys())
        {
            if (key.startsWith("cameras/place_"))
            {
                settings.remove(key);
            }
        }
        for (const auto& entry : saved)
        {
            settings.setValue(keyFor(entry.first), entry.second);
        }
        settings.sync();
    }

    // Ancien comportement : camera 1/2/3 = index 0/1/2, presente si elle s'ouvre.
    CameraSetup::Placements legacyPlacements()
    {
        CameraSetup::Placements all;
        for (int position = 0; position < CameraRegistry::kPositionCount; ++position)
        {
            CameraSetup::Placement& slot = all[position];
            slot.position = position;
            slot.openCvIndex = position;
            cv::VideoCapture capture;
            slot.present = capture.open(position);
            if (slot.present)
            {
                capture.release();
            }
        }
        return all;
    }
}

namespace CameraSetup
{
    Placements placements()
    {
        if (!CameraEnumerator::isSupported())
        {
            return legacyPlacements();
        }

        const auto detected = CameraEnumerator::list();
        QSettings settings(settingsFilePath(), QSettings::IniFormat);
        const auto saved = loadSaved(settings, detected);
        const CameraRegistry::Assignment assignment = CameraRegistry::assignPositions(detected, saved);
        if (assignment.changed)
        {
            writeSaved(settings, assignment.savedPositions);
        }

        Placements result;
        for (int position = 0; position < CameraRegistry::kPositionCount; ++position)
        {
            Placement& slot = result[position];
            slot.position = position;
            slot.openCvIndex = assignment.openCvIndexByPosition[position];
            slot.present = slot.openCvIndex >= 0;
            slot.uniqueId = QString::fromStdString(assignment.uniqueIdByPosition[position]);
            slot.deviceName = QString::fromStdString(assignment.nameByPosition[position]);
        }
        return result;
    }

    int openCvIndexForPosition(int position)
    {
        if (position < 0 || position >= CameraRegistry::kPositionCount)
        {
            return -1;
        }
        return placements()[position].openCvIndex;
    }

    int positionForOpenCvIndex(int openCvIndex)
    {
        if (!CameraEnumerator::isSupported())
        {
            return (openCvIndex >= 0 && openCvIndex < CameraRegistry::kPositionCount) ? openCvIndex : -1;
        }
        const Placements current = placements();
        for (const Placement& slot : current)
        {
            if (slot.present && slot.openCvIndex == openCvIndex)
            {
                return slot.position;
            }
        }
        return -1;
    }

    void setPositionForOpenCvIndex(int openCvIndex, int position)
    {
        if (!CameraEnumerator::isSupported())
        {
            return;
        }
        const auto detected = CameraEnumerator::list();
        std::string id;
        for (const auto& camera : detected)
        {
            if (camera.openCvIndex == openCvIndex && camera.isTableCamera)
            {
                id = camera.uniqueId;
            }
        }
        if (id.empty())
        {
            return;
        }
        QSettings settings(settingsFilePath(), QSettings::IniFormat);
        const auto saved = loadSaved(settings, detected);
        writeSaved(settings, CameraRegistry::moveToPosition(saved, id, position));
    }

    int presentCount()
    {
        int count = 0;
        for (const Placement& slot : placements())
        {
            if (slot.present)
            {
                ++count;
            }
        }
        return count;
    }

    QString title(int position)
    {
        return QString::fromUtf8(CameraRegistry::positionTitle(position));
    }

    QString where(int position)
    {
        return QString::fromUtf8(CameraRegistry::positionDescription(position));
    }
}
