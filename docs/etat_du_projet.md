# Snooker Player - ou on en est (2027-01-01)

## Avancement (estimation, pas une mesure)

Environ **65 %** au total.

| Partie | Avancement |
|---|---|
| Points, regles, telecommandes, ecrans (comptage manuel) | 95 % |
| Version Mac | 90 % |
| Cameras : calibrage, assemblage, couleurs | 70 % |
| Replacement des billes et alerte "joueur snooke" | 30 % |
| Score compte par les cameras | 15 % |

## 1. Termine

- **Comptage complet** : points, breaks, fautes, Miss, Free ball, fin de frame et de
  match, egalite sur la noire. Tout le reglement officiel a ete passe en revue.
- **Telecommandes** : PC 1 (complete), PC 2 (simplifiee) et telephone, avec le
  menu **Autre** (bille touchante, sorties de table, recommencer la frame,
  conceder la frame ou le match, correction arbitre).
- **Retour** multi-niveaux avec confirmation, avertissement des Miss repetes.
- Ecrans : joueurs, tournoi, parametres, tutoriels, reglement.
- **Version Mac**. Il n'y a pas encore d'installateur : le logiciel tourne depuis le
  dossier des sources.

## 2. Cameras : essaye sur la vraie table

- Les 3 cameras sont calibrees et reconnues par leur port USB.
- Table assemblee en direct avec les cameras 1+2, puis 2+3.
- Reconnaissance des couleurs avec les cameras 2+3.
- Comptage des rouges empochees dans "Table en direct" : 4 sur 4 en direct.

## 3. Fait, pas encore essaye avec les cameras en direct

- Fenetre "Calibrer..." et "Verifier l'alignement".
- "Exercices de reglage..." (26 etapes a l'ecran).
- Manuel de montage des nouveaux marqueurs (`manuel_nouveaux_qrcode.pdf`).

## 4. A faire

1. Controler la camera 3 : 15-16 mm d'ecart sur les photos du matin du 2027-01-01
   (reglage fin du raccord). Calibrage non modifie.
2. Faire les exercices de reglage, surtout avec la camera 1, moins testee.
3. Essayer les 3 cameras ensemble (petite rallonge USB passive necessaire).
4. Relier les cameras au score : le mode "Automatique" n'est pas encore disponible,
   et le total des rouges empochees n'alimente pas le score des joueurs.
5. Guide de replacement des billes et alerte "Vous semblez etre snooke" (le calcul
   est pret et teste) : a brancher sur les positions des cameras.

Details techniques : `camera_stable_id_and_macos_port.md`,
`photo_entre_chaque_coup.md`, `free_ball_snooker_detection.md`.

## Mis de cote volontairement

Voix plus naturelle sous Windows (le Mac est deja bon), cameras reseau (IP/PoE),
IA de detection (seulement si OpenCV seul echoue), plusieurs tables sur un
Mac, fiche d'installation par salle, snooker a 4 joueurs et a 6 rouges.

## Regle de travail

Pour l'instant tous les essais se font sur le Mac. Avant de reprendre sur le PC
Windows : recuperer d'abord la version de GitHub (`git pull`), sans jamais copier
les fichiers a la main.
