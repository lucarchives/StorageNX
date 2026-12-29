# StorageNX

[English](README.md)

Homebrew Switch : voir ce qui prend de la place sur la carte SD, puis copier, déplacer ou supprimer.

## Installation

Il faut une Switch qui lance déjà des homebrews (Atmosphère).

1. Ouvrir le dossier `switch` de la carte SD et y copier le dossier `StorageNX` de `StorageNX.zip`. Ne pas remplacer le dossier `switch` lui-même.
2. Lancer **StorageNX** depuis le menu homebrew.

La suppression de jeux, de mises à jour et de DLC n'a pas encore été essayée sur une vraie console : commencer par un petit contenu facile à réinstaller.

L'application suit la langue de la console : français, espagnol, et anglais pour toutes les autres.

## Boutons

| Bouton | Action |
|---|---|
| L / R | Fichiers, Jeux, Homebrews, Outils |
| A | Ouvrir un dossier, afficher un texte ou une image (JPEG, PNG), voir les mises à jour et DLC d'un jeu |
| B | Dossier parent, fermer, annuler |
| X | Copier, déplacer, coller, renommer, nouveau dossier, supprimer, tout sélectionner |
| Y | Sélectionner plusieurs fichiers, jeux, homebrews, mises à jour ou DLC |
| - | Choisir le tri (taille ou nom) et le type de fichiers à afficher |
| ZL / ZR, gauche / droite | Page précédente / suivante |
| + | Quitter |

Tactile : toucher une ligne la choisit, la toucher encore l'ouvre. Toucher son icône la coche. Glisser fait défiler. Le menu de gauche, le chemin et les boutons affichés se touchent aussi.

## Outils

- **Rechercher** : par nom, sans tenir compte des accents ni des majuscules.
- **Plus gros fichiers** : les 100 plus lourds, tous dossiers confondus, sauf ceux de `Nintendo` et `emuMMC`.
- **Nettoyer** : fichiers cachés de Mac et Windows, corbeille du Mac, rapports de crash, dossiers vides (non cochés d'office). Rien n'est supprimé sans confirmation. Les dossiers vides de `atmosphere`, `bootloader` et `switch` ne sont pas proposés, et `Nintendo` et `emuMMC` ne sont pas examinés.
- **Trouver les doublons** : fichiers d'au moins 1 Mo, comparés octet par octet, hors `Nintendo` et `emuMMC`. « Garder un seul exemplaire » coche les autres.
- **Fichiers corrompus** : lit chaque fichier en entier, hors `Nintendo` et `emuMMC`, et liste ceux qui sont illisibles, incomplets ou abîmés. Les ZIP et les PNG sont vérifiés à l'octet près ; les NRO, OVL, NSP, NSZ, XCI, XCZ, 7z, JPEG, WebP, MP4, MOV et M4A sont contrôlés sur leur structure ; pour le reste (ROM, sauvegardes), seules les erreurs de lecture se voient. Les petits fichiers passent d'abord, et B arrête en gardant ce qui est trouvé. Un fichier utilisé par le système peut être signalé à tort comme illisible. Pour un jeu installé, utilisez la vérification de la console (+ sur le jeu, puis la gestion du logiciel).

## Supprimer des jeux et des homebrews

Dans les onglets Jeux et Homebrews, Y coche plusieurs éléments, puis X ouvre « Supprimer » et « Tout sélectionner ». Supprimer un jeu supprime aussi ses mises à jour et ses DLC ; les sauvegardes sont conservées. En cas d'erreur, StorageNX s'arrête et nomme le jeu concerné. Supprimer un homebrew efface son dossier dans `switch`, pas les fichiers qu'il range ailleurs.

## Mises à jour et DLC

Dans l'onglet Jeux, A montre les mises à jour et les DLC installés. A sur l'un d'eux, puis X, le supprime ; Y permet d'en cocher plusieurs. Le jeu doit être fermé. Sans sa mise à jour, un jeu revient à sa version d'origine et des sauvegardes récentes pourraient ne plus s'ouvrir. StorageNX ne touche jamais aux sauvegardes.

## Tri et filtres

Le bouton - ouvre une fenêtre : tri par taille ou par nom, et type de fichiers à afficher (images, vidéos et musique, archives, jeux et homebrews, textes). Avec un filtre, les dossiers restent visibles pour circuler, mais « Sélectionner tous les fichiers » ne les coche pas. Dans « Plus gros fichiers », le filtre montre les 100 plus gros de ce type sur toute la carte.

Pendant le travail d'un outil, une fenêtre montre l'étape, une barre avec le pourcentage et le dossier ou fichier en cours. B annule.

## À savoir

- La première ouverture lit toute la carte. Les tailles sont ensuite gardées dans `switch/StorageNX/sizes.txt`. Après des changements faits depuis un ordinateur ou une autre application, ouvrir un dossier corrige sa taille, mais pas ce qui a changé plus profondément. Pour tout relire : X dans Fichiers, puis « Actualiser les tailles ».
- Le système de la Switch ne montre pas les fichiers dont le nom contient des accents ou des caractères japonais. Tous les homebrews sont concernés. Leur taille n'est pas comptée et copier un dossier les oublie ; déplacer un dossier les garde. StorageNX ne les supprime jamais : il refuse d'effacer le dossier et l'explique. Utilisez un ordinateur pour les renommer ou les supprimer.
- Il n'y a pas de corbeille : une suppression est définitive.
- Coller n'écrase jamais rien : en cas de doublon, le nouveau s'appelle « nom (2) ».
- Une copie annulée ou ratée est effacée.
- Les dossiers système (Nintendo, emuMMC, atmosphere, bootloader…) demandent X au lieu de A pour confirmer.

## Compiler et tester

`./build.sh` (devkitPro avec switch-sdl2 et switch-sdl2_ttf) crée les applications dans `dist`. Les textes et leurs traductions sont dans `source/core/lang.cpp`. `tests/mac/run.sh images` lance les tests sur Mac et y enregistre les écrans.

## Licence

StorageNX est sous [licence MIT](LICENSE). Les bibliothèques et les polices incluses gardent leurs propres licences : voir [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt).
