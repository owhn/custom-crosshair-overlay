// strings.h - textes de l'interface. Anglais = langue de base, français en option (Paramètres > Langue).
// Pour ajouter une langue : une colonne de plus dans STRINGS, une entrée dans kLangNames / kLangCodes.
#pragma once

#define STRINGS(X)                                                                                                    \
    /* onglets */                                                                                                     \
    X(TabGeneral, L"General", L"Général")                                                                             \
    X(TabEditor, L"Editor", L"Éditeur")                                                                               \
    X(TabSettings, L"Settings", L"Paramètres")                                                                        \
    /* Général : jeux */                                                                                              \
    X(GrpGames, L"Games (one profile per .exe)", L"Jeux (profils par .exe)")                                          \
    X(AddExe, L"Add an .exe…", L"Ajouter un .exe…")                                                                   \
    X(Remove, L"Remove", L"Retirer")                                                                                  \
    X(HelpTip, L"How to find a game's .exe", L"Trouver le .exe d'un jeu")                                             \
    X(NoticeTitle, L"Adding a game", L"Ajouter un jeu")                                                               \
    X(Notice,                                                                                                         \
      L"Finding a game's .exe:\n\n"                                                                                   \
      L"1. Launch the game, then open Task Manager (Ctrl+Shift+Esc).\n"                                               \
      L"2. Right-click the game and choose \"Go to details\": the highlighted line is the .exe name.\n"               \
      L"3. Right-click that line and choose \"Open file location\": Explorer opens the folder to browse to "          \
      L"with \"Add an .exe…\".\n\n"                                                                                   \
      L"Some games run several processes (e.g. VALORANT.exe and VALORANT-Win64-Shipping.exe): adding both does no "   \
      L"harm.\n\n"                                                                                                    \
      L"The game must run in borderless windowed mode: nothing can be drawn over exclusive fullscreen.",              \
      L"Trouver le .exe d'un jeu :\n\n"                                                                               \
      L"1. Lance le jeu, puis ouvre le Gestionnaire des tâches (Ctrl+Maj+Échap).\n"                                   \
      L"2. Clic droit sur le jeu → « Accéder aux détails » : la ligne surlignée est le nom du .exe.\n"                \
      L"3. Clic droit sur cette ligne → « Ouvrir l'emplacement du fichier » : l'Explorateur ouvre le dossier où "     \
      L"aller avec « Ajouter un .exe… ».\n\n"                                                                         \
      L"Certains jeux lancent plusieurs processus (ex. VALORANT.exe et VALORANT-Win64-Shipping.exe) : ajouter les "   \
      L"deux ne pose pas de problème.\n\n"                                                                            \
      L"Le jeu doit être en mode fenêtré sans bordure : rien ne peut s'afficher par-dessus le plein écran exclusif.") \
    X(NoGameSel, L"(no game selected)", L"(aucun jeu sélectionné)")                                                   \
    X(Enabled, L"Crosshair enabled for this game", L"Crosshair actif pour ce jeu")                                    \
    X(OffsetX, L"Offset X:", L"Décalage X :")                                                                         \
    X(OffsetY, L"Y:", L"Y :")                                                                                         \
    X(OffsetHint, L"Fine center correction, in pixels.", L"Correction fine du centre, en pixels.")                    \
    X(GrpStatus, L"Status", L"État")                                                                                  \
    /* Général : crosshair du jeu */                                                                                  \
    X(GrpCrosshair, L"Crosshair of the selected game", L"Crosshair du jeu sélectionné")                               \
    X(PickFile, L"Other file…", L"Autre fichier…")                                                                    \
    X(UseEditor, L"Use the editor's crosshair", L"Utiliser celui de l'éditeur")                                       \
    X(ToEditor, L"Edit in the editor →", L"Modifier dans l'éditeur →")                                                \
    X(LibPick, L"Saved crosshairs: click one to use it for this game.", L"Crosshairs enregistrés : clic = l'utiliser pour ce jeu.") \
    X(NoImage, L"(no image)", L"(aucune image)")                                                                      \
    X(NotFound, L" (not found)", L" (introuvable)")                                                                   \
    /* Éditeur */                                                                                                     \
    X(New, L"New", L"Nouveau")                                                                                        \
    X(Open, L"Open…", L"Ouvrir…")                                                                                     \
    X(Save, L"Save…", L"Enregistrer…")                                                                                \
    X(Undo, L"Undo", L"Annuler")                                                                                      \
    X(Clear, L"Clear", L"Effacer")                                                                                    \
    X(Size, L"Size:", L"Taille :")                                                                                    \
    X(ApplySize, L"Apply", L"Appl.")                                                                                  \
    X(Color1, L"Color 1", L"Couleur 1")                                                                               \
    X(Color2, L"Color 2", L"Couleur 2")                                                                               \
    X(Key1, L"key 1", L"touche 1")                                                                                    \
    X(Key2, L"key 2", L"touche 2")                                                                                    \
    X(Alpha, L"Alpha:", L"Alpha :")                                                                                   \
    X(MirrorH, L"Mirror ↔", L"Miroir ↔")                                                                              \
    X(MirrorV, L"Mirror ↕", L"Miroir ↕")                                                                              \
    X(Generator, L"Generator", L"Générateur")                                                                         \
    X(Length, L"Length", L"Longueur")                                                                                 \
    X(Thickness, L"Thickness", L"Épaisseur")                                                                          \
    X(Gap, L"Gap", L"Écart")                                                                                          \
    X(Outline, L"Outline", L"Contour")                                                                                \
    X(CenterDot, L"Center dot", L"Point central")                                                                     \
    X(TStyle, L"T-style (no top)", L"Style T (sans haut)")                                                            \
    X(OutlineColor, L"Outline color:", L"Couleur contour :")                                                          \
    X(Generate, L"Generate", L"Générer")                                                                              \
    X(EditorHelp,                                                                                                     \
      L"Left click: draw\nRight click: erase\nCtrl + click: eyedropper\n"                                             \
      L"Click a color square to change it\n\nRed marks: center pixel. Odd size = exact center.",                      \
      L"Clic gauche : dessiner\nClic droit : gommer\nCtrl + clic : pipette\n"                                         \
      L"Clic sur un carré de couleur : la modifier\n\nRepères rouges : pixel central. Taille impaire = centre exact.") \
    X(Preview, L"Preview at screen center", L"Aperçu au centre de l'écran")                                           \
    X(ExactCenter, L" (exact center)", L" (centre exact)")                                                            \
    X(EvenSize, L" (even size: ambiguous center)", L" (taille paire : centre ambigu)")                                \
    X(LibEdit, L"Library: click = open in the editor, Del = delete", L"Bibliothèque : clic = ouvrir dans l'éditeur, Suppr = supprimer") \
    X(LibAdd, L"Save to library…", L"Ajouter l'éditeur…")                                                             \
    X(LibDir, L"Open folder", L"Ouvrir le dossier")                                                                   \
    /* Paramètres */                                                                                                  \
    X(GrpShortcuts, L"Shortcuts", L"Raccourcis")                                                                      \
    X(ShowHide, L"Show/hide the crosshair:", L"Afficher/masquer le crosshair :")                                      \
    X(Apply, L"Apply", L"Appliquer")                                                                                  \
    X(ShortcutsInfo,                                                                                                  \
      L"This hotkey is global: it works while the game has focus.\n"                                                  \
      L"In this window: F11 = full screen, Ctrl+Tab = next tab.\n"                                                    \
      L"In the editor: 1 / 2 = brush color 1 / 2 (by key position, any keyboard layout), Ctrl+Z = undo.",             \
      L"Ce raccourci est global : il fonctionne pendant que le jeu a le focus.\n"                                     \
      L"Dans cette fenêtre : F11 = plein écran, Ctrl+Tab = onglet suivant.\n"                                         \
      L"Dans l'éditeur : 1 / 2 = couleur 1 / 2 (position de la touche, tout clavier), Ctrl+Z = annuler.")             \
    X(GrpSystem, L"System", L"Système")                                                                               \
    X(Startup, L"Launch at Windows startup", L"Lancer au démarrage de Windows")                                       \
    X(StartMin, L"Start minimized to the notification area", L"Démarrer réduit dans la zone de notification")         \
    X(Quit, L"Quit (closing the window only minimizes it)", L"Quitter (fermer la fenêtre = réduire)")                 \
    X(GrpLanguage, L"Language", L"Langue")                                                                            \
    X(LangLabel, L"Interface language:", L"Langue de l'interface :")                                                  \
    /* état */                                                                                                        \
    X(StImgMissing, L": profile image not found.", L" : image du profil introuvable.")                                \
    X(StShownOn, L"Crosshair shown on ", L"Crosshair affiché sur ")                                                   \
    X(StGameArea, L"\nGame area: ", L"\nZone de jeu : ")                                                              \
    X(StManual, L"Crosshair shown manually.\n", L"Crosshair affiché manuellement.\n")                                 \
    X(StToHide, L" to hide it.", L" pour le masquer.")                                                                \
    X(StToShow, L" to show it.", L" pour l'afficher.")                                                                \
    X(StPreview, L"Editor preview at the center of the screen.", L"Aperçu de l'éditeur au centre de l'écran.")       \
    X(StNoGame, L"No game from the list is running: crosshair hidden.\n",                                             \
      L"Aucun jeu de la liste n'est lancé : crosshair masqué.\n")                                                     \
    X(StHidden, L" is running: crosshair hidden.\n", L" lancé : crosshair masqué.\n")                                 \
    X(StMinimized, L" is minimized: crosshair hidden.", L" est réduit : crosshair masqué.")                           \
    X(StWaiting, L" is running: waiting for its window.", L" lancé : en attente de sa fenêtre.")                      \
    X(StHotkeyTaken, L"Show/hide hotkey unavailable (already in use).",                                               \
      L"Raccourci afficher/masquer indisponible (déjà pris).")                                                        \
    X(HotkeyNone, L"The hotkey", L"Le raccourci")                                                                     \
    X(KeyShift, L"Shift+", L"Maj+")                                                                                   \
    /* messages */                                                                                                    \
    X(ErrSave, L"Could not save ", L"Impossible d'enregistrer ")                                                      \
    X(ErrTooBig, L"Image too large for the editor (max ", L"Image trop grande pour l'éditeur (max ")                  \
    X(DelQ1, L"Delete \"", L"Supprimer « ")                                                                           \
    X(DelQ2, L"\" from the library?\n\n", L" » de la bibliothèque ?\n\n")                                             \
    X(DelUsed, L"\n\nWarning: it is used by ", L"\n\nAttention : il est utilisé par ")                                \
    X(ErrDelete, L"Could not delete the file.", L"Suppression impossible.")                                           \
    X(ErrHotkey, L"This hotkey is already used by another application.",                                              \
      L"Ce raccourci est déjà utilisé par une autre application.")                                                    \
    X(ErrStartup, L"Could not change the startup shortcut.", L"Impossible de modifier le raccourci de démarrage.")    \
    X(FilterExe, L"Executables (*.exe)\0*.exe\0", L"Exécutables (*.exe)\0*.exe\0")                                    \
    X(FilterImg,                                                                                                      \
      L"Images (*.bmp;*.png;*.gif;*.ico;*.tif;*.jpg)\0*.bmp;*.png;*.gif;*.ico;*.tif;*.tiff;*.jpg;*.jpeg\0"            \
      L"All files\0*.*\0",                                                                                            \
      L"Images (*.bmp;*.png;*.gif;*.ico;*.tif;*.jpg)\0*.bmp;*.png;*.gif;*.ico;*.tif;*.tiff;*.jpg;*.jpeg\0"            \
      L"Tous les fichiers\0*.*\0")                                                                                    \
    X(FilterSave, L"32-bit bitmap with alpha (*.bmp)\0*.bmp\0PNG (*.png)\0*.png\0",                                   \
      L"Bitmap 32 bits avec alpha (*.bmp)\0*.bmp\0PNG (*.png)\0*.png\0")                                              \
    /* zone de notification */                                                                                        \
    X(TrayOpen, L"Open", L"Ouvrir")                                                                                   \
    X(TrayShow, L"Show crosshair\t", L"Afficher le crosshair\t")                                                      \
    X(TrayCrosshairOf, L"Crosshair for ", L"Crosshair de ")                                                           \
    X(TrayQuit, L"Quit", L"Quitter")                                                                                  \
    X(TrayHint, L"Still running here. Right-click to quit.", L"Toujours actif ici. Clic droit pour quitter.")         \
    /* crosshairs fournis au premier lancement (noms de fichiers) */                                                  \
    X(PClassic, L"Classic green", L"Classique vert")                                                                  \
    X(PThick, L"Thick green", L"Épais vert")                                                                          \
    X(PDot, L"Cross + red dot", L"Croix + point rouge")                                                               \
    X(PCyan, L"Cyan dot", L"Point cyan")                                                                              \
    X(PT, L"T-style yellow", L"Style T jaune")                                                                        \
    X(PThin, L"Thin white cross", L"Croix blanche fine")                                                              \
    X(PCircle, L"Green circle", L"Cercle vert")

enum StrId {
#define X(id, en, fr) s##id,
    STRINGS(X)
#undef X
    sCount
};

enum Lang { kLangEn = 0, kLangFr = 1, kLangCount };
static const wchar_t* const kLangNames[kLangCount] = {L"English", L"Français"};
static const wchar_t* const kLangCodes[kLangCount] = {L"en", L"fr"};

static const wchar_t* const kStrings[kLangCount][sCount] = {
    {
#define X(id, en, fr) en,
        STRINGS(X)
#undef X
    },
    {
#define X(id, en, fr) fr,
        STRINGS(X)
#undef X
    },
};
