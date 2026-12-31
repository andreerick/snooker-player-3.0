#pragma once
#include <opencv2/core.hpp>
#include <fstream>
#include <string>

// =====================================================================
// TableDimensions
// ---------------------------------------------------------------------
// Cotes d'un billard, propres a chaque table, en millimetres. Elles sont
// mesurees a la jonction bande/bois (vert contre marron), un repere fixe
// et bien visible sur les images des cameras. La surface ou roulent les
// billes (de bord de bande a bord de bande) s'en deduit.
//
// Enregistrees dans table.yml, a cote de settings.ini et des
// calibrations camera_N.yml : lues par l'application et par les outils de
// calibration. Sans fichier, les valeurs par defaut donnent 357 x 178 cm.
// =====================================================================
struct TableDimensions
{
    int junctionLengthMm = 3660;
    int junctionWidthMm = 1870;
    int cushionWidthMm = 45; // de la jonction au bord de la bande

    double playingLengthCm() const { return (junctionLengthMm - 2 * cushionWidthMm) / 10.0; }
    double playingWidthCm() const { return (junctionWidthMm - 2 * cushionWidthMm) / 10.0; }

    bool isValid() const
    {
        return junctionLengthMm >= 2500 && junctionLengthMm <= 4000
            && junctionWidthMm >= 1200 && junctionWidthMm <= 2100
            && cushionWidthMm >= 20 && cushionWidthMm <= 80;
    }

    // Valeurs par defaut si folderPath/table.yml est absent ou incoherent.
    static TableDimensions load(const std::string& folderPath)
    {
        const std::string path = folderPath + "/table.yml";
        TableDimensions read;
        if (!std::ifstream(path).good())
        {
            return read;
        }
        cv::FileStorage fs(path, cv::FileStorage::READ);
        if (!fs.isOpened())
        {
            return read;
        }
        read.junctionLengthMm = static_cast<int>(fs["junction_length_mm"]);
        read.junctionWidthMm = static_cast<int>(fs["junction_width_mm"]);
        read.cushionWidthMm = static_cast<int>(fs["cushion_width_mm"]);
        return read.isValid() ? read : TableDimensions{};
    }

    bool save(const std::string& folderPath) const
    {
        cv::FileStorage fs(folderPath + "/table.yml", cv::FileStorage::WRITE);
        if (!fs.isOpened())
        {
            return false;
        }
        fs << "junction_length_mm" << junctionLengthMm;
        fs << "junction_width_mm" << junctionWidthMm;
        fs << "cushion_width_mm" << cushionWidthMm;
        return true;
    }
};
