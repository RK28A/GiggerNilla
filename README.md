# GiggerNilla

Mod menu pour Gilla (Quest, `com.playgilla.gilla`).

## Utilisation

1. Activer le mode développeur sur le Quest et le brancher en USB au PC.
2. Lancer `GiggerNilla.exe`, choisir `1`.
3. Dans le jeu : bouton **A** (manette droite) ouvre le menu au-dessus de la main gauche. On appuie sur une ligne en la touchant avec la main droite.

| Ligne | Effet |
|---|---|
| FLY | Active le vol. Gâchette droite maintenue : on avance dans la direction de la main droite. |
| VITESSE + / - | Règle la vitesse du vol. |

Le fly se coupe tout seul dans une salle publique avec d'autres joueurs.

`GiggerNilla.exe` propose aussi la restauration du jeu d'origine (`2`) et les logs du mod (`3`).

## Build

```
ANDROID_NDK_HOME=/chemin/vers/ndk ./build.sh
```

Sortie : `dist/GiggerNilla.exe`. Le workflow GitHub `build` (manuel ou sur un tag `v*`) produit le même fichier.

## Structure

- `mod/` : lib ARM64 chargée dans le jeu.
- `installer/` : outil PC qui récupère l'APK via ADB, y ajoute le mod, le signe et le réinstalle.
