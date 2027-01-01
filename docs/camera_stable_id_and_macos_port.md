# Identification stable des cameras + portage macOS

Note de passation ecrite le 2026-09-18 (session Windows) pour la session
Claude Code qui travaille sur le Mac. Contexte : il y aura une version
Windows ET une version macOS de Snooker Player, et les vrais tests
camera/vision se feront sur le Mac (c'est la que vit le montage physique a
3 cameras).

## Le probleme

`ArucoCalibrationTool.cpp` ouvre chaque camera par un simple index entier :

```cpp
cv::VideoCapture cap(std::stoi(source)); // source = "0", "1" ou "2"
```

Le manuel de calibration (`manuel_calibration_cameras.docx`) attribue un
role PHYSIQUE precis a chaque index :

- Camera 0 : bout "baulk" de la table (billes jaune/verte/marron), inclinee ~4°
- Camera 1 : verticale, centree au-dessus de la bille bleue (camera de reference)
- Camera 2 : bout "noire" de la table (billes rose/noire), inclinee ~4° (sens oppose)

Ce mapping index -> role physique n'est PAS garanti stable par l'OS : apres
un redemarrage, un debranchement/rebranchement, ou juste un ordre de
detection different au demarrage, la camera qui repondait a l'index 0 peut
tres bien repondre a l'index 1 la fois suivante. Si ca arrive, l'appli
applique silencieusement la mauvaise calibration a la mauvaise camera —
aucune erreur visible, juste une detection qui devient fausse.

Le montage physique actuel aggrave le risque : les 3 cameras USB passent
par des extendeurs USB-vers-Ethernet-vers-USB (cable RJ45 sur 3-5m) avant
d'arriver sur le Mac en 3 sorties USB-C separees — encore un intermediaire
dont l'ordre de detection au boot n'est pas garanti.

## Ce qu'il faudrait construire

Remplacer l'ouverture par index brut par une identification basee sur un
identifiant STABLE, propre a chaque camera physique, plutot que sur l'ordre
de detection.

Sur macOS, ca passe par AVFoundation : chaque `AVCaptureDevice` a un
`uniqueID` qui reste generalement stable pour un meme port physique. Ca
demande du code Objective-C++ (`.mm`) pour enumerer les peripheriques et
faire correspondre "quel uniqueID physique = quel role (0/1/2 du manuel)",
puis retrouver quel index OpenCV/`cv::VideoCapture` correspond a cet
uniqueID au demarrage.

Sur Windows, l'equivalent serait une enumeration DirectShow/Media
Foundation par device path ou numero de serie (pas fait non plus a ce
jour — le code actuel est deja index-brut sur les deux plateformes).

Idee d'approche, a valider/adapter cote Mac :
1. Au premier lancement (ou via un ecran de config), enumerer les
   peripheriques disponibles avec leur identifiant stable.
2. Demander a l'utilisateur (ou detecter automatiquement via un motif
   visuel/marqueur ArUco specifique a chaque camera) quel identifiant
   correspond a quel role (0/1/2).
3. Sauvegarder cette association (fichier de config, genre `cameras.yml` a
   cote des calibrations existantes `camera_<N>.yml`).
4. Au demarrage normal, retrouver l'index `cv::VideoCapture` courant a
   partir de l'identifiant stable sauvegarde, plutot que de supposer que
   l'ordre n'a pas change.

Pas encore decide qui code quoi (Mac ou Windows) — cette note sert juste a
transferer le contexte, pas a figer une repartition du travail.

## References

- `docs/manuel_calibration_cameras.docx` — geometrie/roles des 3 cameras (authoritative)
- `ArucoCalibrationTool.cpp` — ou l'ouverture par index brut se trouve actuellement
- Montage physique : pince de fixation sur le rail + boitier caméra + bras flexible, cameras reliees au Mac (4 ports USB-C) via des extendeurs USB-vers-Ethernet-vers-USB sur 3-5m

## Etat au 2026-12-29 (session Mac)

Fait :
- macOS : la camera est reconnue par son port USB (`uniqueID` AVFoundation) et
  affectee a sa place sur la table (`CameraRegistry`, `CameraEnumerator.mm`,
  `CameraSetup`, `settings.ini [cameras]`). Les 3 ELP ont le meme numero de
  serie : c'est le port qui les distingue.
- Windows : `CameraEnumerator.cpp` n'est qu'un bouchon (retour a "index = place").
  Pas encore compile ni teste sous Windows.
- `ArucoCalibrationTool` : options `--largeur`, `--longueur`, `--hauteur`, `--inclinaison` pour des
  marqueurs poses ailleurs qu'aux positions du manuel.
- Camera 3 calibree et verifiee sur le Mac : environ 1 cm d'ecart sur 1 m (8 mm sur
  toute la largeur). Deformation de l'objectif negligeable : ne pas la corriger.

Reste a faire :
- camera 2 : `calibrateFromTwoPoints` n'admet pas de reflexion, alors que la pose
  du guide (`guide_pose_marqueurs_aruco.pdf`) donne un repere en miroir ;
- l'application de match ne charge pas encore `camera_N.yml` ;
- macOS : sortir `settings.ini` et les autres donnees du paquet `.app` (chaque
  ecriture casse la signature).

## Etat au 2026-12-30 : assemblage des 3 cameras

- `TableCapture` redresse chaque image avec sa calibration (`camera_0..2.yml`)
  et la place sur un plan de 357 x 178 cm (10 px/cm, baulk a droite, bord jaune
  en haut). Zones : 0-130 cm camera 1, 130-227 camera 2, 227-357 camera 3.
  Sans les 3 calibrations, ancien collage cote a cote, avec un avertissement.
- L'application lit les `camera_N.yml` a cote de `settings.ini`.
- Calibration a 2 marqueurs (camera 2) : effet miroir corrige.
- Verifie par `TableCaptureTests` (images fabriquees) et avec des photos reelles
  (cameras 1 et 2 calibrees approximativement pour l'essai). Pas essaye avec
  3 cameras branchees.
- A faire : calibrer les cameras 1 et 2 ; la detection des couleurs de
  `BallDetector` n'est pas fiable sur les photos ELP (rouges non trouvees,
  couleurs inventees), y compris sur les photos non assemblees.

## Pose des marqueurs prevue (decidee le 2026-12-30, pas encore essayee)

Les cotes dans la longueur partent des jonctions bande/bois. Dans la largeur,
mesurer de centre a centre entre deux marqueurs face a face (--largeur) : le
papier (environ 10 cm) est plus large que le bois (environ 9 cm). Tous les
marqueurs dans le meme sens. Voir plan_pose_marqueurs.png. Distance au centre
du marqueur :

| Marqueurs | Depuis la jonction du bout | Distance |
|---|---|---|
| 1, 3 | baulk | 200 mm |
| 2, 4 | baulk | 1180 mm |
| 5 | baulk | 1680 mm |
| 6 | noire | 1680 mm |
| 7, 9 | noire | 1180 mm |
| 8, 10 | noire | 200 mm |

`ArucoCalibrationTool --longueur` attend des cm depuis le bord de la bande :
retirer 4,8 cm aux distances ci-dessus.

Cotes de cette table (2026-12-31) : longueur de jonction a jonction 3663 mm,
largeur 1870 mm. Elles se reglent dans Parametres > Dimensions de la table
(fichier `table.yml`, a cote de settings.ini). Largeur de bande mesuree :
48 mm, soit une surface de jeu de 3567 x 1774 mm.

A mesurer : distance entre centres en travers. Cables USB de 10 m commandes (prendre des cables actifs) ;
les cameras sont reconnues par leur port USB, a verifier apres changement.

## Etat au 2026-12-31 (fin de journee)

Cameras calibrees avec le nouveau plan (fichiers locaux, `calibration/` n'est pas
dans git ; copies a cote de settings.ini) :

- **Camera 1** (prise 0x14330000, `camera_0.yml`) : ecart en travers 1985 mm.
  Controle au ruban : 2 rouges 600 (calcule 587), blanche-jaune 1120 (calcule
  1109), point marron a environ 810 mm de la jonction baulk (calcule 805).
  Precision d'environ 1 cm.
- **Camera 2** (prise 0x14230000, `camera_1.yml`) : marqueurs 2, 4, 5, 6, 9,
  residus < 0,5 mm, ecart en travers 1991 mm. **A verifier** : centre de la
  pastille du point bleu depuis la jonction cote jaune (calcule 950 mm, milieu
  exact 935 mm). Pas encore de controle avec des billes.
- **Camera 3** (prise 0x14400000, `camera_2.yml`) : **a refaire**, l'ancien
  fichier date de l'ancienne pose des marqueurs.

A faire ensuite : mesure du point bleu, camera 3, controle de l'assemblage des
3 vues, reconnaissance des couleurs (BallDetector).

Methode utilisee (scripts dans `calibration/outils/`, avec des cotes ecrites en
dur) : hauteur 134 cm et inclinaison lues dans la mire ; homographie sur les
centres des marqueurs, l'ecart en travers etant cale sur les jonctions
bande/bois vues dans la photo (ou mesure au ruban) ; correction au plan des
centres des billes. `CalibrationTool` et `ArucoCalibrationTool` ne font pas
encore cette recherche des jonctions.

Pieges : fermer Snooker Player (et l'outil Calibrer) avant une photo 4K, sinon
elle sort en 1920x1080 ; apres chaque reconstruction, macOS redemande
l'autorisation camera (rouvrir la mire apres "Autoriser").

## Table en direct (2026-12-31)

Parametres > Camera > "Table en direct..." (`LiveTableDialog`) : affiche le plan
assemble en direct, avec les seules cameras branchees et calibrees
(`TableCapture::buildAvailableTableImage`), les limites des zones, la date de
chaque calibrage et la cadence mesuree. Les cameras sont ouvertes a l'ouverture
de la fenetre : la rouvrir apres un branchement. Essaye sur les photos des
cameras 1 et 2 ; pas encore avec de vraies cameras en direct.

Ajouts du 2027-01-01 : case "Voir les videos des cameras" (images cote a cote,
sans assemblage) et bordure de 15 cm autour de la surface de jeu dans la vue
assemblee, pour voir les poches (`buildAvailableTableImage(..., marginCm)`).
Cameras 1 et 2 essayees en direct : environ 5 images/s. Bordure pas encore
verifiee a l'ecran.

Camera 3 calibree (`camera_2.yml`, marqueurs 7-10, inclinaison 13,5) : ecart en
travers 1980 mm ; bout noir a 6 mm, point noir a 2 mm, point rose a 6 mm des
cotes attendues. Les rallonges actives de 10 m changent l'identifiant de la
prise (camera 3 : 0x14430000, ajustee a la main dans settings.ini).

Raccord cameras 2/3 : la camera 3 etait decalee de 12 mm en travers ; camera_2.yml
deplace de 10 mm vers le bord vert (ecart restant environ 2 mm, billes alignees a
l ecran). L ecart d environ 1 cm dans la longueur sur les marqueurs est normal
(parallaxe : ils sont plus hauts que le centre des billes).

Raccord 2/3 affine avec la bille blanche en deux positions sur le raccord (2027-01-01) :
camera_2.yml ajuste (-5 mm au raccord, 0 a la noire, +3,5 mm vers le bord vert) ; les deux
cameras placent la bille au meme endroit a 1 mm pres. Methode a reutiliser pour le raccord 1/2.

Reconnaissance des couleurs (2027-01-01) : BallDetector::detectBallsCombined refait (tout ce qui
n est pas du tapis, couleur jugee sur la bille entiere, cercles pour les paquets de rouges).
Sur photos cameras 2+3 : 8 billes sur 8 et 15 rouges sur 15 (avant : jaune et blanche seules).
Limites : objets poses sur la table parfois pris pour des billes ; camera 1 et suivi en match
pas encore testes. Photos de test : calibration/test_couleurs_*.png (non versionnees).

Tests cameras 2+3 apres la correction des couleurs (2027-01-01), tous reussis :
1) 10 billes bien nommees, y compris contre une bande, collees entre elles et sur le raccord.
2) Bille empochee (deux essais, photos avant/apres passees dans VisionGameBridge) : 1 point
   compte, pas de fausse faute sur la blanche deplacee. Pas encore en direct dans l application
   (suivi automatique affiche "bientot").
3) Main en chevalet et queue au-dessus de la table : aucune bille inventee.

Main et manche (2027-01-01) : une forme qui n est pas du tapis et sort de la table (bras, queue)
n est plus prise pour une bille rose ou noire. Verifie sur video : 0 bille inventee.

Comptage des rouges empochees (2027-01-01) : case "Compter les rouges empochees" dans
"Table en direct" (Reglages). Classe RedPotCounter : on compte les rouges qui manquent quand les
billes sont a l arret et que personne n est au-dessus de la table (le suivi de trajectoire ratait
une bille rapide). Verifie sur les videos des essais (2 sur 2, 4 sur 4) puis en direct dans
l application avec les cameras 2+3 (4 sur 4). Une rouge retiree a la main est comptee. Le total n alimente pas
encore le score des joueurs.

Raccord cameras 1/2 (2027-01-01) : environ 1 cm d ecart apres rebranchement. camera_0.yml regle sur
camera 2 (rien ne bouge au bout baulk). Regler sur une BILLE, pas sur les marqueurs : ils sont plus
hauts que la bille, le reglage marqueurs seul laissait 18 mm en longueur. Controle bille : 0 mm au
milieu, 5 mm pres de la bande verte. La zone vue par les deux cameras va de 109 a 124 cm du baulk.
Second affinage du raccord 1/2 (meme jour) : lignes des bandes et du bois a 1,3 mm pres au lieu
de 2,8 mm, billes a 3 mm au plus.

## Calibrage dans l'application et exercices de reglage (2027-01-01)
- "Calibrer..." ouvre CameraCalibrationDialog (remplace CalibrationTool) : cotes saisies, hauteur lue
  dans la mire, calcul par les marqueurs (MarkerCalibration), ancien reglage garde a cote.
- "Verifier l'alignement" : jonction bande/bois des deux cotes, 5 mm maximum. Sur les photos du matin :
  cameras 1 et 2 dans la tolerance, camera 3 a 15-16 mm (reglage fin du raccord). Rien n'a ete change :
  a recontroler camera branchee.
- "Exercices de reglage..." : 26 etapes a l'ecran (TuningExercises, TuningDialog). Resultats et photos
  dans le dossier "reglage" a cote de l'application. Pas encore essaye avec les cameras en direct.
- Manuel de montage des nouveaux marqueurs : `manuel_nouveaux_qrcode.pdf`.
