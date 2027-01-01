#pragma once

class QWidget;

// GuideDialog ("Guide")
// Les diapos de la presentation (assets/guide/diapo_NN.jpg), affichees dans
// l'application a l'etape en cours. La fenetre ne bloque rien : elle reste a
// cote de la mire ou du calibrage, et se ferme avec l'ecran qui l'a ouverte.
namespace Guide
{
    // Numeros des diapos ou chaque etape commence.
    constexpr int kSommaire = 2;
    constexpr int kQrCodes = 4;
    constexpr int kMire = 9;
    constexpr int kCalibrage = 10;

    void open(QWidget* parent, int slide);
}
