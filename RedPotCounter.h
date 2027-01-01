#pragma once

#include "BallDetector.h"

#include <vector>

// =====================================================================
// RedPotCounter
// ---------------------------------------------------------------------
// Compte les rouges empochees. Les rouges ne sont jamais remises en jeu :
// on compte donc celles qui manquent quand toutes les billes sont a
// l'arret et que personne n'est au-dessus de la table. Suivre la bille
// jusqu'a la poche ne suffit pas (une bille rapide est perdue en route).
// Une rouge retiree a la main est comptee aussi.
// =====================================================================
class RedPotCounter
{
public:
    // A appeler pour chaque image : billes trouvees (en pixels d'une image
    // d'environ 1280 de large), presence d'un joueur, heure en secondes.
    void update(const std::vector<DetectedBall>& balls, bool personOnTable, double seconds);

    void reset();
    // Repart des billes visibles sans effacer le total (a utiliser quand
    // une camera disparait ou revient : ce qu'on voit change d'un coup).
    void rebase();

    int potted() const { return m_potted; }
    // Vrai quand le total tient compte de la situation actuelle.
    bool upToDate() const { return m_upToDate; }

private:
    std::vector<DetectedBall> m_previous;
    double m_calmSince = 0.0;
    double m_lastDrop = -100.0;
    int m_calmFrames = 0;
    int m_baseline = -1;   // rouges vues au dernier moment calme
    int m_potted = 0;
    int m_lastAmount = 0;
    bool m_upToDate = false;
};
