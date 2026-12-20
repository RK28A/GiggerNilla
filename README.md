# GiggerNilla

Mod menu pour Gilla.

## Utilisation (jeu sur PC)

1. Lancer Gilla.
2. Lancer `GiggerNilla.exe` : il trouve le jeu en cours et y injecte le mod. Rien n'est modifié sur le disque, il faut réinjecter à chaque lancement du jeu.
3. Dans le jeu : bouton **A** (manette droite) ouvre le menu au-dessus de la main gauche. On appuie sur une ligne en la touchant avec la main droite.

| Ligne | Effet |
|---|---|
| FLY | Active le vol. Gâchette droite maintenue : on avance dans la direction de la main droite. |
| VITESSE + / - | Règle la vitesse du vol. |

Le fly se coupe tout seul dans une salle publique avec d'autres joueurs.

Les logs du mod sont dans `%LOCALAPPDATA%\GiggerNilla\mod.log` (option `2` de l'exe).

## Utilisation (jeu sur le casque)

Si Gilla tourne sur le Quest (`com.playgilla.gilla`), l'option `3` de l'exe ajoute le mod dans l'APK via ADB (mode développeur, casque en USB). L'option `4` restaure le jeu d'origine.

## Build

```
ANDROID_NDK_HOME=/chemin/vers/ndk ./build.sh
```

Il faut aussi `x86_64-w64-mingw32-g++` et Go. Sortie : `dist/GiggerNilla.exe`. Le workflow GitHub `build` (manuel ou sur un tag `v*`) produit le même fichier.

## Structure

- `mod/` : le mod, compilé en DLL Windows x64 et en lib Android ARM64.
- `installer/` : l'exe, qui embarque les deux.
