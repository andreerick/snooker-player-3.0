#pragma once
#include "CameraCalibration.h"
#include "TableDimensions.h"
#include <opencv2/opencv.hpp>
#include <array>
#include <vector>
#include <string>

// =====================================================================
// TableCapture
// ---------------------------------------------------------------------
// Assemble les images des 3 cameras en UNE SEULE image de la table.
//
// Quand les 3 calibrations (camera_0.yml .. camera_2.yml) sont chargees,
// chaque image est redressee et replacee a sa position reelle sur un plan
// de la table vu de dessus : longueur horizontale, baulk a droite, bord
// jaune en haut, kPixelsPerCm pixels par centimetre. Les cameras n'ont
// donc pas besoin d'etre parfaitement alignees.
//
// Chaque camera fournit sa zone : camera 1 = 0->130 cm depuis le baulk,
// camera 2 = 130->227 cm, camera 3 = 227->357 cm (avec, si besoin, le
// complement pris chez la voisine).
//
// Sans calibration complete, les images sont seulement collees cote a
// cote (ancien comportement) : le resultat n'est alors pas exploitable
// pour des mesures.
// =====================================================================
class TableCapture
{
public:
    static constexpr double kPixelsPerCm = 10.0;

    // overlapPixels : utilise uniquement sans calibration (collage).
    explicit TableCapture(int overlapPixels = 60);

    // Cotes du billard (voir TableDimensions). Les calibrations doivent
    // avoir ete faites avec les memes cotes.
    void setTableDimensions(const TableDimensions& table);

    // Lit camera_0.yml, camera_1.yml, camera_2.yml dans folderPath.
    // Renvoie true seulement si les trois sont lus.
    bool loadCalibrations(const std::string& folderPath);
    bool isCalibrated() const;
    // Numeros (1, 2, 3) des cameras sans calibration.
    std::vector<int> uncalibratedCameras() const;

    // Assemble les 3 images, dans l'ordre camera 1 (baulk), camera 2
    // (centre), camera 3 (noire).
    cv::Mat buildFullTableImage(
        const cv::Mat& camera0,
        const cv::Mat& camera1,
        const cv::Mat& camera2
    ) const;

    // Vue en direct : comme ci-dessus, mais avec les seules cameras
    // disponibles (image non vide ET calibree) ; ce qu'aucune ne voit reste
    // noir. Renvoie une image vide si aucune n'est disponible.
    // marginCm : bordure ajoutee tout autour de la surface de jeu, pour
    // voir les poches, les bandes et le bois.
    cv::Mat buildAvailableTableImage(const cv::Mat (&cameras)[3], double pixelsPerCm, double marginCm = 0.0) const;

    // Limites des 3 zones, en cm depuis le baulk : 0, 1|2, 2|3, longueur.
    std::array<double, 4> zoneLimitsCm() const;

    // Sauvegarde l'image complete sur disque, avec un nom horodate. Si
    // shotNumber >= 0, le numero du coup est inclus dans le nom du
    // fichier (meme convention que BallMapRecorder::saveSnapshot), pour
    // retrouver facilement la photo prise a un coup donne en cas de
    // contestation ou de miss a verifier. A appeler apres CHAQUE coup,
    // pas seulement en fin de frame : c'est la seule preuve visuelle
    // de l'etat reel de la table a cet instant.
    // Renvoie le chemin du fichier sauvegarde, ou une chaine vide en cas d'echec.
    std::string saveSnapshot(const cv::Mat& fullTableImage, const std::string& folderPath, int shotNumber = -1) const;

private:
    int m_overlapPixels;
    CameraCalibration m_calibrations[3];
    TableDimensions m_table;

    cv::Mat projectOnTable(const cv::Mat* cameras, double pixelsPerCm, double marginCm) const;

    // Rogne la moitie du recouvrement de chaque cote d'une image du
    // milieu, pour ne garder que sa partie "unique".
    cv::Mat trimOverlap(const cv::Mat& image, bool trimLeft, bool trimRight) const;
};
