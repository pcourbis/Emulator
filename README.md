# HP48 g/gx X.Window Emulator & Debugger

*The aim of this tool is to mimic the Saturn Processor & HP48g/gx hardware to
decompile assembly code & sys-RPL calls.*

Voir <http://www.courbis.fr/spip.php?article82>

(c) P. Courbis 1992-2027 — Reproduction interdite

## Sommaire

- [Installation et utilisation](#installation-et-utilisation)
- [Compilation](#compilation)
- [Principe et outils](#principe-et-outils)
- [Utilisation de l'émulateur](#utilisation-de-lémulateur)
- [Problèmes connus](#problèmes-connus-emulator)
- [Optimisations](#optimisations-décembre-2026)
- [Bugs, historique et anecdote](#bugs-historique-et-anecdote)

## Installation et utilisation

### Installation

1. Compiler avec `make`.
2. Le fichier `rom` contient la ROM de la HP48 sous forme d'un dump
   hexadécimal (`2369B108DAD...`) ; par défaut c'est la version GX R. Pour en
   utiliser une autre, copier l'un des fichiers du répertoire `roms/` à sa
   place (ex. `cp roms/SX/rom_J rom`).
3. Lancer `mkdb` pour créer les banques de données.
4. Lancer `emulator` pour lancer l'émulateur.

Remarque : sous Cygwin, l'émulation X.Window doit être lancée et `emulator`
démarré depuis une fenêtre ayant des droits d'affichage sur le serveur X (le
mieux est de lancer un terminal depuis le menu X de Cygwin et de démarrer
l'émulateur dedans).

Les ROM disponibles (répertoire `roms/`) sont les suivantes :

| Modèle | Versions |
|---|---|
| HP48sx | A, B, C, D, E, J |
| HP48gx | K, L, M, P, R |

### Mode d'emploi de l'émulateur

Lorsque l'émulateur est lancé, en plus des messages affichés dans la console
de lancement, deux fenêtres s'affichent :

- une représentation de la HP48 avec son écran et son clavier. Les touches du
  clavier sont cliquables : 1 clic pour enfoncer la touche. Elle est relâchée
  automatiquement au RTI suivant (AUTORELEASE, case à cocher en bas de la
  fenêtre de supervision, voir plus bas), sauf la touche [ON] qui se relâche
  par un second clic ;
- une fenêtre de supervision.

Cette dernière permet :

- de lancer l'exécution (bouton **Run**) ;
- de faire du pas à pas en mode stoppé (**Step**) ;
- de la stopper (bouton **Stop**, qui remplace le bouton Step en mode Run) ;
- de poser un point d'arrêt (**Break**, qui devient **Clr Brk** pour
  l'enlever) ;
- de forcer la mise à jour de l'écran (**Update DSP**) ;
- de quitter l'émulateur (**Quit**) ;
- de réinitialiser le processeur (**Reset CPU**) : tous les registres sont
  remis à leur valeur de lancement (A à D, R0 à R4, D0, D1, RSTK et son
  watermark, OUTPUT, INPUT, CARRY, P, HST, STATUS, Cycles, mode hexadécimal,
  interruptions), les modules mémoire et les registres d'entrées-sorties
  sont remis comme au lancement (tous les modules déconfigurés sauf IO en
  00100) et l'exécution repart à l'adresse 00000. Le point
  d'arrêt, les options et le mode Run / pas à pas sont conservés ;
- de « réveiller » la HP, c'est-à-dire de la sortir du mode SHUTDOWN
  (**Wakeup**) ;
- de dumper les informations calculées (**Dump Data**). Ceci est fait
  automatiquement lorsqu'on quitte l'émulateur ;
- d'activer ou non le relâchement automatique des touches (case
  **Autorelease keys**, en bas de la fenêtre) ;
- de stopper l'exécution en cas de débordement de la pile des retours (case
  **Stop on stack overflow**, en bas de la fenêtre, décochée par défaut).

Les boutons sont disposés sur deux lignes :

| | | | |
|---|---|---|---|
| Run | Step / Stop | Break | Reset CPU |
| Wakeup | Update DSP | Dump Data | Quit |

Au-dessus des boutons est affiché le code désassemblé en cours
d'exécution (adresse, instruction).

Sous les boutons sont affichés une décompilation du sysRPL en cours
d'exécution (symbole s'il est connu et séquence hexadécimale), puis la valeur
des différents registres (PC, D0, D1...). Pour D0 et D1, la zone mémoire
pointée est elle aussi affichée.

En cliquant sur le carré à gauche d'un registre, il est possible d'en éditer
la valeur (voir « Modification des registres » dans
[Utilisation de l'émulateur](#utilisation-de-lémulateur)).

Lorsque la calculatrice a fonctionné un certain temps, il est possible de
convertir les banques de données en une version lisible à l'aide du programme
`decompile`.

### Exemple de listing produit par Print

`Print` crée les fichiers `Dump_xxx`, `xxx` correspondant aux différentes
banques décodées, sous une forme lisible. Voici par exemple le début de la ROM
de la 48 :

```
00000 : 23 p= #3 / Nibbles used here : 5 (R)
00002 : 69B1 goto #001BC

00006 : 08DAD F100



0000F : 85E st=1 (14)

00012 : 4F0 goc #00022


00015 : 86F ?st=0 (15)

00018 : 80 goyes #00020


0001A : 06 rstk=c

0001C : 6120 goto #0003E


00020 : 03 rtncc


00022 : 87F ?st=1 (15)

00025 : 5F goyes #0001A
```

On voit que les 6 premiers quartets ont été utilisés lors du boot mais que
les 6 quartets situés à l'adresse 00006 ne l'ont pas été. Par contre le code
en 0000F a, lui, été utilisé. De plus, 5 quartets ont été lus en 00000.

## Compilation

| Commande | Effet |
|---|---|
| `make` | construit tous les outils |
| `make emulator` | construit seulement l'émulateur |
| `make archive` | crée l'archive des sources dans le répertoire parent, sous le nom `<répertoire>.tgz` (ex. `../Saturn-Debugger.tgz`). `Book` et `Book_S` y sont vides ; la rom et les fichiers `.db` ne sont pas archivés (base à recréer avec `mkdb`). |

Le Makefile ne connaît pas les dépendances vers les fichiers `.h` : après une
modification d'un en-tête, supprimer les `.o` concernés (ou tous les `.o`)
avant de relancer `make`.

Dépendances (paquets Cygwin) : X11 (libX11), libXft, fontconfig, freetype.
Pour un texte lissé quand l'affichage est zoomé, une des polices suivantes
doit être installée : Liberation Mono, DejaVu Sans Mono ou Source Code Pro.

Le Makefile compile avec `-O2 -flto=auto` (optimisation à l'édition de liens,
qui permet d'intégrer les petites fonctions d'accès à la base de `db.c` dans
`em.c`).

`odemulator` est la variante qui travaille directement sur les fichiers `.db`
(`WORK_ON_DISK`) au lieu de les charger en mémoire. Tous les objets qui
incluent `db.h` doivent alors être compilés avec `-DWORK_ON_DISK` (`odem.o`,
`odlabels.o`, `oddb.o`, `odinterface.o`), car `struct module` n'a pas la même
structure dans les deux modes.

## Principe et outils

Le but est de désassembler et commenter le code de la ROM de la HP48 en
l'exécutant. L'émulateur exécute le code et, pour chaque instruction
rencontrée, écrit dans une base de données son désassemblage (commentaire) et
la marque comme « utilisée ». Les autres outils créent cette base, la
complètent (objets RPL, bibliothèques, polices) et la publient sous forme de
listings.

Chaîne de travail habituelle, dans le répertoire de la base :

| Étape | Commande | Rôle |
|---|---|---|
| 1 | `mkdb` | crée une base vide à partir du fichier `rom` |
| 2 | `emulator` | exécute le code et le commente (autant de sessions que nécessaire ; la base s'enrichit) |
| 3 | `ExtractObjects` | liste les objets RPL repérés (fichier `Objects`) |
| 4 | `mkdir -p Book ; decompile` | décompile bibliothèques et objets dans `Book/` |
| 5 | `PrepBook_S` | trie et renomme les tables de `Book/` dans `Book_S/` |
| 6 | `Print` | produit les listings complets (`Dump_*`) |

### La base de données

Une base est un ensemble de fichiers, un par module mémoire de la HP48 :

| Fichier | Contenu |
|---|---|
| `Rom.db_r` | ROM |
| `Io.db_r`, `Io.db_w` | registres d'entrée/sortie (zone lue par le processeur / zone écrite : elles sont distinctes) |
| `Ram.db_r` (+ `Ram.db_w`) | RAM interne, 256 Ko |
| `BankController.db_r` | contrôleur de banques (4 Ko) |
| `Card1.db_r` | carte port 1 (32 Ko) |
| `MultiBankCard2.db_r` | carte port 2 (128 Ko, plusieurs banques) |
| `Comments.db` | texte des commentaires et des titres |

Pour un module, le fichier `_w` est un lien vers le fichier `_r` s'il est en
écriture ; son absence signifie que le module est en lecture seule. Chaque
quartet de la mémoire est un enregistrement qui contient sa valeur, des
indicateurs (utilisé, objet RPL, externe...), un niveau et la position de son
commentaire et de son titre dans `Comments.db`.

Fichiers d'étiquettes : `Entries.a` (adresses et noms connus, lu par
l'émulateur et `decompile`), `NewEntries.a` (écrit par l'émulateur),
`Book/entries.a` (écrit par `decompile`).

### Les outils

**`mkdb`** — Crée une base neuve et vide dans le répertoire courant à partir
du fichier `rom` (un caractère hexadécimal par quartet) : `Rom.db_r` avec le
contenu de la ROM, et les autres modules remplis de zéros (Io, Ram en
lecture/écriture, BankController, Card1 et MultiBankCard2 en lecture seule),
plus un `Comments.db` vide.
**Attention : écrase la base existante, commentaires compris.**

**`emulator`** — Émulateur et désassembleur interactif (voir
[Utilisation de l'émulateur](#utilisation-de-lémulateur)). Les modifications
de la base sont écrites à la sortie (bouton Quit) ou à la demande (bouton
Dump Data).

**`odemulator`** — Même chose, mais en travaillant directement sur les
fichiers au lieu de les charger en mémoire : beaucoup plus lent, utile si la
mémoire manque. Pas de bouton Dump Data (les écritures sont immédiates).

**`ExtractObjects`** — Parcourt la ROM et écrit dans le fichier `Objects`
l'adresse de chaque quartet marqué comme objet RPL dans la base (marquage fait
par l'émulateur). Ce fichier sert à la passe 4 de `decompile`.

**`decompile`** — Décompileur RPL. Il lit la table des bibliothèques en RAM,
puis décompile :

- passe 2 : les bibliothèques ;
- passe 3 : une liste d'objets intéressants (`libs.h`) ;
- passe 4 : les objets du fichier `Objects` (passe sautée si absent) ;
- passe 5 : réexamen des étiquettes et des références externes ;
- passe 6 : les polices de caractères (chaque caractère est dessiné en
  commentaire).

Il écrit une table par type d'objet dans `Book/` (REAL, STRING, PROGRAM, CODE,
LIBRARY...), plus Code, Asm, Prefixed, Errors, Xlibs et les nouvelles
étiquettes dans `Book/entries.a`. Le répertoire `Book` doit exister : sinon
`decompile` s'arrête avec le message « The directory Book must exist... ». Il
ajoute aussi commentaires et titres dans la base (ROM), qui est réenregistrée
à la fin.

**`oddecompile`** — Même chose en travaillant sur les fichiers
(`WORK_ON_DISK`).

**`PrepBook_S`** (script shell) — Trie (`sort -u`) chaque table de `Book/` et
la copie dans `Book_S/` sous un nom court en minuscules (alge, chars, dir,
libdata...).

**`Print`** — Produit les listings commentés de toute la base, un fichier par
module : `Dump_rom`, `Dump_io`, `Dump_ram`, `Dump_card1`, `Dump_card2`,
`Dump_card3`.

**`odPrint`** — Même chose en travaillant sur les fichiers.

**`peek adresse`** — Affiche le numéro du module et les 40 quartets situés à
l'adresse donnée (en hexadécimal), par exemple : `peek 7A2B3`.

**`type`** — Lit une liste d'adresses dans le fichier `types` et écrit dans
`types.res` le type de l'objet RPL situé à chaque adresse, d'après son
prologue.

**`cru2crp`** — Filtre stdin → stdout qui convertit les fins de ligne Unix
(LF) en fins de ligne DOS (CR LF).

**`mk`** (script shell) — Lance `make all`.

## Utilisation de l'émulateur

```
emulator [--zoom n | --max-zoom écran]
         [--calc-zoom n | --calc-max-zoom écran]
         [--control-zoom n | --control-max-zoom écran]
```

**`--zoom n`** — Agrandit les deux fenêtres n fois. n va de 1 à 3 et peut être
décimal (point ou virgule : `2.5` ou `2,5`).

**`--max-zoom écran`** — Calcule le plus grand zoom pour lequel les deux
fenêtres tiennent sur l'écran indiqué. Le nom de l'écran ne tient pas compte
des majuscules :

| Nom | Taille |
|---|---|
| `hd`, `720p` | 1280x720 |
| `fhd`, `fullhd`, `1080p` | 1920x1080 |
| `qhd`, `1440p` | 2560x1440 |
| `4k`, `uhd`, `2160p` | 3840x2160 |
| `5k` | 5120x2880 |
| `LxH` | taille quelconque, par exemple `2560x1600` |
| `auto` | taille réelle de l'écran X |

**`--calc-zoom n`**, **`--calc-max-zoom écran`** — Même chose pour la
calculatrice seule.

**`--control-zoom n`**, **`--control-max-zoom écran`** — Même chose pour la
fenêtre de contrôle seule.

Une option propre à une fenêtre l'emporte sur `--zoom` ou `--max-zoom`, qui
s'applique alors seulement à l'autre fenêtre. Par exemple
`--max-zoom auto --calc-zoom 1` laisse la calculatrice sans zoom et donne à la
fenêtre de contrôle le plus grand zoom qui tient sur l'écran. Avec
`--max-zoom` seul, les deux fenêtres reçoivent le même zoom, le plus grand
pour lequel toutes deux tiennent sur l'écran.

Dans chaque groupe (général, calculatrice, contrôle), les options `zoom` et
`max-zoom` ne peuvent pas être utilisées ensemble. Les deux formes
`--option valeur` et `--option=valeur` sont acceptées.

**Zoom de chaque fenêtre :**

- la fenêtre de contrôle (désassemblage, boutons, registres) utilise le zoom
  demandé, décimal compris ;
- la calculatrice utilise le zoom demandé arrondi à l'entier le plus proche, ou moins
  si elle ne tient pas sur l'écran, pour que chaque pixel de l'écran LCD soit
  un carré de n x n points (1 point en x1, 4 en x2, 9 en x3). Le zoom retenu
  est affiché au lancement (« Calculator window : zoom x3 »).

**Polices :**

- sans zoom : police bitmap 6x10 ;
- avec zoom : police lissée (Xft) Liberation Mono, à défaut DejaVu Sans Mono
  ou Source Code Pro, dans la plus grande taille qui tient dans les lignes de
  texte ; la police choisie est affichée au lancement. Chaque fenêtre a sa
  propre police, adaptée à son zoom (une seule si les deux zooms donnent la
  même taille de caractères). Si aucune n'est installée, l'émulateur prend la plus
  grande police bitmap X adaptée (Terminus de préférence).

**Fichiers :** l'émulateur se lance dans le répertoire de la base (Rom.db,
Io.db, Ram.db..., Comments.db, Entries.a). Les étiquettes sont lues dans
`Entries.a` et écrites dans `NewEntries.a`.

**Mode Run :** pour aller plus vite, la fenêtre de contrôle n'est redessinée
qu'environ toutes les 40 ms (`REFRESH_PERIOD_MS` dans `em.c`). Chaque
instruction est quand même exécutée, commentée et enregistrée dans la base.
Tout est redessiné à l'arrêt (Stop, breakpoint) et pendant une saisie. En pas
à pas, chaque instruction est affichée.

**SHUTDOWN :** pendant un SHUTDOWN (HP éteinte ou en attente d'une touche),
le processeur est arrêté mais les timers et l'écran continuent au rythme réel
(processeur à 8192 × `TIMER2_TICK` Hz, soit environ 1,75 MHz) : l'horloge de
la HP reste à l'heure, l'émulateur ne consomme presque pas de processeur et
la fenêtre de contrôle reste réactive (textes redessinés toutes les 40 ms).
Seuls les pixels de l'écran LCD qui changent sont envoyés au serveur X.

**Stop on stack overflow :** la pile des retours (RSTK) a 8 niveaux ; un push
(GOSUB, GOSUBL, GOSBVL, RSTK=C, interruption) sur une pile pleine fait
disparaître le niveau le plus profond. Chaque niveau mémorise s'il contient
une valeur poussée (un pop fait entrer un 0 non poussé par le bas, une valeur
saisie à la main compte comme poussée). Si la case est cochée et qu'un push
perd ainsi une valeur poussée, l'exécution s'arrête après l'instruction
fautive (comme sur un point d'arrêt) et le message
`Stack overflow at <adresse> : RSTK value <valeur> lost` est affiché dans la
zone de désassemblage et sur la sortie d'erreur.

**Affichage de la RSTK :** seules les valeurs poussées (GOSUB, RSTK=C,
interruption, saisie manuelle…) sont affichées. Le `00000` inséré en haut de
la pile lors d'un dépilage reste `00000` pour l'émulateur mais n'est pas
affiché (`RSTK[n]=` vide), ce qui le distingue d'un `00000` poussé
volontairement. Après un lancement ou un Reset CPU, tous les niveaux sont
donc vides. Un trait horizontal (watermark) marque
l'utilisation maximale de la pile depuis le dernier reset : il est placé
au-dessus du niveau le plus profond atteint (sous `RSTK[0]` si rien n'a été
poussé, au-dessus de `RSTK[7]` si la pile a été pleine). Le bouton
**Reset watermark**, au bout du trait, le ramène au niveau actuellement
utilisé. Si la pile a débordé (un push a perdu une valeur poussée, que la
case « Stop on stack overflow » soit cochée ou non), l'indication
**Exhausted** apparaît à droite du bouton, suivie de `Last lost value :`
et de la dernière valeur perdue, jusqu'au prochain Reset watermark
(ou Reset CPU).

**Modification des registres :** un clic sur la case à gauche d'un registre
ouvre une petite fenêtre au-dessus du désassemblage (de même pour le bouton
Break : « Set breakpoint »).

| Registre | Saisie |
|---|---|
| PC (« Jump to address »), D0, D1, RSTK | 5 chiffres hexadécimaux |
| A, B, C, D, R0 à R4 | 16 chiffres hexadécimaux (cadrés à droite si moins) |
| OUTPUT / INPUT / P | 3 / 4 / 1 chiffres hexadécimaux |
| CARRY, HST (MP SR SB XM), STATUS (bits 15 à 0) | binaire |
| Cycles | décimal (les timers gardent leur rythme) |
| Mode | boutons Hexadecimal / Decimal / Cancel |
| Interrupts | boutons Enabled / Disabled / Cancel |

Pour Mode et Interrupts, le bouton en vidéo inverse (valeur actuelle au
départ) se choisit au clavier : flèches ou Tab pour changer, Entrée ou
Espace pour valider, Échap pour abandonner. Les lignes des modules mémoire
(0 à 5) ne sont pas modifiables. La nouvelle valeur est rappelée dans la
zone de désassemblage.

Pour les valeurs numériques, la fenêtre contient un champ d'édition et les
boutons OK et CANCEL :

- seuls les chiffres de la base sont acceptés (0-9, A-F ou a-f en
  hexadécimal, 0-9 en décimal, 0-1 en binaire), sans dépasser la taille du
  registre ; les minuscules sont converties en majuscules ;
- la valeur proposée est sélectionnée : taper un chiffre la remplace,
  Backspace ou Suppr l'effacent, une flèche permet de la modifier ;
- le curseur clignote ; flèches gauche/droite, Début, Fin ou un clic dans le
  champ le déplacent ; Backspace efface à gauche, Suppr à droite ; quand le
  champ est plein, la frappe remplace le chiffre sous le curseur ;
- Entrée ou OK valide, Échap ou CANCEL abandonne.

## Problèmes connus (emulator)

Relevés lors d'une revue du code en décembre 2026. Sauf mention **[CORRIGÉ]**
ou **[PROTÉGÉ]**, ils ne sont pas corrigés à ce jour.

1. `db.h` : la macro `DB_Write5` écrit 4 quartets au lieu de 5
   (`DB_WriteN(4, ...)`). Elle n'est pas utilisée actuellement.

2. **[CORRIGÉ]** `em.c` : les lectures mémoire champ A ne comptaient pas le
   même nombre de cycles selon le registre de destination (a=dat0 A :
   19 + (PC&1) + (D&1), c=dat0 A : 23 + (PC&1) + (D&1)). La bonne valeur est
   celle de c=dat0 ; a=dat0 A et a=dat1 A (`Execute_142`, `Execute_143`)
   comptent désormais aussi 23 + (PC&1) + (D&1).

3. `em.c` : sauts relatifs. Seul goto (`Execute_6`) ramène l'adresse calculée
   dans l'espace de 20 bits (% 0x100000). goc/gonc (`Execute_4`,
   `Execute_5`), gosub (`Execute_7`), golong (`Execute_8C`) et gosubl
   (`Execute_8E`) ne le font pas : un saut négatif près de l'adresse 0 donne
   une adresse énorme (calcul en unsigned long).

4. `em.c` : instructions sur HST.
   - 82x (`Execute_82`) : si plusieurs bits sont donnés, le commentaire ne
     garde que le dernier (ex. « mp=0 » au lieu de « xm=0, mp=0 »).
   - 83x (`Execute_83`) : seuls les masques à un seul bit (1, 2, 4, 8) sont
     acceptés ; un masque combiné arrête l'émulateur alors que le Saturn
     l'accepte.

5. `em.c` (`ReadQ`) : le CRC (`IO_CRC`) est mis à jour pour les lectures en
   RAM, dans le contrôleur de banques (`CARD1_MOD`) et la carte 1
   (`CARD2_MOD`), mais pas dans la carte 2 (`CARD3_MOD`) ni en ROM. Choix à
   vérifier.

6. `em.c` : marge droite de l'écran (`IO_RMRG`). Elle est masquée par 0xffe
   dans `UpdateOneLineMainDisplay` mais pas dans `DisplayMainScreen`, et
   aucune des deux fonctions ne gère une marge négative (valeur 12 bits en
   complément à 2).

7. `em.c` (`main`) : le breakpoint est testé après l'exécution de
   l'instruction située à l'adresse demandée ; l'arrêt se fait donc une
   instruction trop tard.

8. `em.c` (`UpdateIO`) : le bit 0 du registre de contrôle du Timer 1
   (`IO_T1C`) est traité comme un bit « marche » ; seul le Timer 2 en possède
   un. À vérifier sur la documentation matérielle.

9. `db.c` : fichiers non vérifiés.
   - `DumpFiles()` ne vérifie pas que le fichier de chaque module est ouvert
     (plantage si un module est absent).
   - `DB_CloseIt()` ferme le fichier d'écriture IO même si `Io.db_w` est
     absent.
   - Les `fopen` de `Comments.db` et des fichiers de modules ne sont pas
     vérifiés.

10. `db.c` (`DisplayIt`) : écrit sur stderr mais vide le tampon du flux passé
    en paramètre.

11. **[CORRIGÉ]** Format des fichiers `.db` : `struct dbe` et `struct dbinfo`
    contenaient des `long`, dont la taille dépend du système (4 octets sous
    Windows et en 32 bits, 8 sous Cygwin/Linux 64 bits). Elles utilisent
    maintenant des types de taille fixe (`int64_t`, `uint64_t`, `int32_t`),
    qui reproduisent le format de la version Cygwin 64 bits : les bases
    existantes restent lisibles. Les fichiers `.db` sont aussi ouverts en mode
    binaire.

12. **[PROTÉGÉ]** `em.c` : `fs()` et `fe()` renvoient 999 pour un code de
    champ invalide (`FieldF2aA` contient 999 pour les codes 8 à 14).
    `Perform1` et `Perform2` écrivaient alors hors du registre. Elles refusent
    maintenant ce cas et affichent « BUG : invalid field » ; les autres
    utilisations de `fs()`/`fe()` ne sont pas protégées.

13. **[CORRIGÉ]** `em.c` : a=-a et a=-a-1 sur le champ A (opcodes F8 à FF)
    calculaient toujours en hexadécimal (0x100000-a, 0xfffff-a), même en mode
    décimal (setdec). Elles suivent maintenant le mode, comme les mêmes
    instructions sur les autres champs (Bb8 à BbF) : complément à 10 (resp. 9)
    en décimal. Le tracé de courbes (y=x faux après les premiers pixels)
    est correct depuis (testé en décembre 2026, avec ou sans
    « Autorelease keys »).

14. `em.c` : à vérifier dans la documentation du Saturn. c+p+1 (809) et
    a=a+n / a=a-n (818) suivent le mode décimal ; sur le vrai processeur,
    elles seraient toujours hexadécimales. En décimal, a=a+n avec n > 10 sur
    un quartet à 9 ne propage qu'une retenue au lieu de deux.

## Optimisations (décembre 2026)

- Affichage différé en mode Run (voir plus haut) : c'était le principal coût
  de chaque instruction.
- `UpdateIO`, appelée à chaque quartet lu, ne recopie la zone IO écriture
  dans la zone lecture (`CopyIO`) qu'après une écriture dans l'IO. Pour cela,
  `db.c` met à jour l'indicateur `IO_W_Dirty` :
  - `DB_PutEntryW` et `DB_WriteIOW` le positionnent ;
  - `DB_WriteIOR` le positionne seulement pour les adresses que `CopyIO`
    recopie (0x100-0x11F et 0x12A-0x13F) ;
  - `DB_WriteIO` écrit la même valeur dans les deux zones et ne le change
    pas ;
  - `UpdateIO` le remet à 0 après la copie.

  Toute nouvelle fonction qui écrit dans la zone IO doit le positionner.
- `db.c` : `struct dbinfo` est passée par pointeur (`DB_IsIn`, `ItemIndex`,
  `DB_Get`, `DB_Put`) au lieu d'être recopiée à chaque accès à la base.
- Compilation avec `-flto=auto`.

## Bugs, historique et anecdote

### Bugs

- la vitesse (c'est lent, mais tout est émulé, y compris les cycles
  d'horloge) ;
- le contexte n'est pas sauvé lorsqu'on quitte l'émulateur. Il faut reprendre
  toute la séquence de boot au redémarrage ;
- l'affichage est laid. En particulier les inscriptions du clavier ne sont pas
  toutes reprises et il faut avoir une 48 sous les yeux (ou une photo) pour
  connaître toutes les affectations des touches ;
- testé uniquement avec la HP48 pour des ROM versions A, D, J, M, N et L ;
- les bugs du Saturn ne sont pas émulés ;
- l'extinction de l'écran n'est pas gérée (si on éteint la machine,
  l'affichage est rempli de parasites) ;
- certaines fonctions ne marchent pas pour une raison inconnue : le réglage de
  la date/heure ;
- la fonctionnalité AUTORELEASE est incompatible avec certains menus
  (MATRIX...). Elle est activée par défaut et se désactive à tout moment en
  décochant la case « Autorelease keys » en bas de la fenêtre de supervision : les
  touches se relâchent alors par un second clic. Pour la supprimer
  complètement, mettre en commentaire `AUTORELEASE_KEYS` dans `interface.h` et
  recompiler.

### Changelog

**Décembre 2026 :** corrections issues d'une revue du code, options `--zoom`
et `--max-zoom`, zoom entier pour la calculatrice, texte lissé (Xft),
accélération du mode Run, format des fichiers `.db` indépendant du système,
documentation des outils (voir les sections ci-dessus), case à cocher
« Autorelease keys » dans la fenêtre de supervision, fenêtre de saisie
(OK / CANCEL, curseur, flèches, contrôle des chiffres), modification de tous
les registres, correction du tracé de courbes (mode décimal), case à cocher
« Stop on stack overflow », valeurs poussées (seules affichées), watermark de la RSTK avec
indication « Exhausted » et dernière valeur perdue, bouton « Reset CPU »,
boutons sur deux lignes, fenêtre de contrôle réactive pendant un SHUTDOWN,
correction du blocage quand le compteur de cycles diminue (Reset CPU ou
modification de Cycles).

**Juin 2024 :** ajout de déclarations explicites et d'includes pour éviter les
warnings à la compilation, augmentation de la zone mémoire de stockage des
commentaires, ajout d'une fonction « AUTORELEASE » sur les touches (sauf la
touche [ON] et les combinaisons de touches avec [ON]) pour éviter d'avoir à
recliquer pour les désactiver (option à la compilation : `AUTORELEASE_KEYS`
dans `interface.h`, activée par défaut). **Attention :** cette fonctionnalité
empêche certains menus (MATRIX...) de fonctionner.

### TODO

Trouver les bugs !

### Anecdote

Pendant le développement du programme, je suis tombé sur un phénomène
curieux : une colonne de pixels manquait à l'affichage d'une des touches de
fonction du « Try to recover Memory ? » (sur le [NO] me semble-t-il). Après
avoir tenté vainement de débugguer mon programme, j'ai fini par me rendre
compte que le bug venait... du code HP qui oubliait l'affichage de la dernière
colonne de pixels.
