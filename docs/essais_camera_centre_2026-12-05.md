# Premier essai de la camera du centre (Mac) - 5 decembre 2026

Table et camera reelles. Les valeurs "calculees" viennent d'images 1280x720
de la camera, vues dans QuickTime Player.

## Materiel et branchement

- Camera vue par le Mac sous le nom "HD USB CAMERA" (VendorID 13028 / 0x32E4,
  ProductID 791 / 0x0317).
- Avec la rallonge USB 3 m : rien n'apparaissait sur le bus USB. Sans la
  rallonge : detectee. **Rallonge a retester.**
- Elle a disparu une fois, puis est revenue apres rebranchement.
- Sur Mac, OpenCV trie les cameras par identifiant systeme : la camera USB
  prend l'**index 0** (et non 1), la camera du MacBook passe a 1.

## Mesures

| Grandeur | Valeur |
|---|---|
| Hauteur camera / tapis (metre) | **126 cm** |
| Entre les deux lignes vert/marron, en travers (metre) | **187 cm** |
| Entre les centres des marqueurs 5 et 6, en travers (deduit de l'image) | ~188,5 cm |
| Champ vu (calcule avec 188,5 cm) | ~229 x 129 cm |
| Longueur visible relevee au metre (approximative) | 122 cm |
| Champ de vision diagonal a regler dans la mire | ~92 degres |
| Diametre d'une bille a l'image (1280x720) | ~30 px |

Image nette, bien eclairee, sans gros reflet. Billes posees : 2 rouges, noire,
bleue et **rose** (entre la noire et la bleue).

**Rose surexposee** : elle apparait blanche/creme (moyenne R 254, V 253, B 242 ;
rouge sature sur 98 % de sa surface) et a d'abord ete prise pour la blanche.
Les rouges, la noire et la bleue restent bien identifiables. A tester : moins de
lumiere ou une exposition plus basse, rose et blanche posees cote a cote.

## Precision

Distances de centre a centre, mesure au metre approximative.

| Billes | Calcul avec 178 cm | Calcul avec 188,5 cm | Metre |
|---|---|---|---|
| 2 rouges (pres du centre) | 22,4 cm | **23,4 cm** | ~23,5 cm |
| bleue - noire (autres positions) | - | **~76 cm** | ~78 cm |

Pistes pour les 2 cm restants (non departagees) : deformation de l'objectif
grand angle (non corrigee par la calibration a 2 points), marqueur 6 qui avait
bouge, precision des mesures. Objectif souhaitable : moins de 1 cm.

## Problemes trouves (a corriger)

1. **Largeur entre marqueurs** : `ArucoCalibrationTool` suppose que les
   centres des marqueurs 5 et 6 sont a 178 cm l'un de l'autre. Colles sur le
   bois, ils sont a ~188,5 cm. Prevoir un reglage, avec y = -m et 178 + m
   (m = (largeur - 178) / 2), pour la calibration ET pour `--check`.
2. **Bandes des marqueurs 5 et 6 inversees ?** `calibrateFromTwoPoints` est une
   similitude (pas de symetrie miroir). Elle ne colle qu'avec la diagonale
   OPPOSEE a celle du manuel (avec la pose du manuel : ~17 degres d'erreur).
   La pose utilisee pendant l'essai donne une rotation de -90,3 degres et place
   les poches a ~2 cm pres, **a condition que le baulk soit en haut de l'image
   (a confirmer)**. Les cameras 1 et 3 (homographie a 4 points) masquent cette
   inversion.
3. **La calibration n'est pas utilisee en match** : l'application ne charge
   aucun `camera_N.yml` (`CameraSystem::loadAll` n'est pas appele par
   l'interface).
4. **Resolution** : `ArucoCalibrationTool` ne fixe pas la resolution, alors que
   le suivi camera demande la 4K.
5. **Snooker Player se ferme tout seul** quelques secondes apres le lancement,
   par moments : code de sortie 0, aucun rapport de plantage. Cause inconnue
   (verifier d'abord que personne ne clique sur Quitter).
6. Aucun fichier de calibration definitif n'a ete cree (seulement un essai sur
   image, hors du projet).

## Mire : ajout "Place de cette camera"

On choisit camera 1, 2 (centre) ou 3, independamment de l'index systeme : le
cadre, l'inclinaison par defaut et les marqueurs attendus suivent ce choix.
Compile et tests OK, **pas encore valide a l'ecran**.

## Idee a etudier : 3 tiers egaux

- Surface de jeu 357 cm (**a verifier** ; 3,80 m = meuble avec les bords) :
  119 cm par camera, au lieu des zones 130 / 97 / 130.
- Les 3 cameras a 126 cm : chacune voit ~130 cm de longueur, soit ~10 cm de
  recouvrement.
- Les cameras de cote seront peut-etre un peu plus pres du centre : il faudra
  les incliner vers le bout pour viser le point a 119 cm du centre. A 126 cm :
  119 cm -> 0 degre ; 110 -> ~4 ; 105 -> ~6 ; 97 -> ~10. Distance permise par
  les supports a definir.
- A modifier ensuite : zones, positions des marqueurs, mire, manuel.

## A retenir

Les marqueurs ne servent que pendant la calibration. Les retirer ensuite est
possible ; recalibrer si la camera ou la table bouge. Noter leur emplacement
sur le bois.


## Complement du 2026-12-27 (camera au-dessus des billes jaune, verte, marron)

- Camera deplacee cote baulk, 126 cm : distances mesurees a 2-3 % sans calibration
  (jaune-marron-verte : 29,5 cm de chaque cote ; vert-marron 30,5 cm ; blanche-marron 38 cm).
- La camera est inclinee d'environ 8 deg vers le bas de l'image (mire : -7 a -8,5 deg) et tournee
  d'environ 1,5 deg (cote gauche du cadre parallele a la bande, pas le droit).
- Bille rose : centre surexpose (R253 V248 B228, saturation 24 % contre 2 % pour la blanche).
- Exposition manuelle impossible sous macOS pour la ELP (seulement auto / verrouillee) :
  reduire la lumiere, utiliser Webcam Settings, ou curseur Windows (non fait).
