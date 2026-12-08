/*
 * PinglyMotion - the texts, keys and reasons of the menu items that follow
 * the clickable mockup (docs/mockup/index.html), UX phase 1a.
 *
 * One table for the window and for tests/menutexts: the window builds these
 * items from it, and the test checks every text, key and reason exactly. The
 * key is the text the menu shows to the right of the item, as the mockup
 * writes it. An item with a reason is greyed, and the reason is its tip and
 * its status line text (design charter P6: a control that cannot be used says
 * why) until the feature is built.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef MENUSPEC_H
#define MENUSPEC_H

#include <QCoreApplication>
#include <QString>

namespace MenuSpec
{
  struct Item
  {
    const char* id;       // object name of the action
    const char* text;     // as in the mockup; "..." only when a dialog follows
    const char* key;      // as the menu shows it ("" for none)
    const char* reason;   // why it is greyed ("" when it works)
  };

  // File
  inline constexpr Item fileNew = {"fileNewAction", QT_TRANSLATE_NOOP("MenuSpec", "New animation"), "Ctrl+N", ""};
  inline constexpr Item fileExport = {"fileExportAnimAction", QT_TRANSLATE_NOOP("MenuSpec", "Export for Second Life (.anim)..."), "Ctrl+Shift+E", ""};
  inline constexpr Item fileClose = {"fileCloseAction", QT_TRANSLATE_NOOP("MenuSpec", "Close animation"), "Ctrl+W", ""};

  // Edit (UX phase 1b). Undo and Redo work since job B1 (src/undohistory.h): they are greyed
  // with the reasons below while there is nothing to undo or redo. Redo also has Ctrl+Y (redoKeys).
  // Set key works through the key button and its reasons come from the state of the
  // window (the setKey* texts below). Paste mirrored is built since UX phase 3b; its
  // reasons come from the state too (ClipSpec::pasteBlocked, src/timelineclip.h).
  inline constexpr Item editUndo = {"editUndoAction", QT_TRANSLATE_NOOP("MenuSpec", "Undo"), "Ctrl+Z", ""};
  inline constexpr Item editRedo = {"editRedoAction", QT_TRANSLATE_NOOP("MenuSpec", "Redo"), "Ctrl+Shift+Z", ""};
  // every key that does Undo and Redo, the first is the one the menu shows (the mockup's keys)
  inline constexpr const char* undoKeys[] = {"Ctrl+Z"};
  inline constexpr const char* redoKeys[] = {"Ctrl+Shift+Z", "Ctrl+Y"};
  // why Undo and Redo are greyed, and what the status line says after them (the mockup's texts)
  inline constexpr const char* nothingToUndo = QT_TRANSLATE_NOOP("MenuSpec", "Nothing to undo yet.");
  inline constexpr const char* nothingToRedo = QT_TRANSLATE_NOOP("MenuSpec", "Nothing to redo. Redo works after Undo.");
  inline constexpr const char* undone = QT_TRANSLATE_NOOP("MenuSpec", "Undone.");
  inline constexpr const char* redone = QT_TRANSLATE_NOOP("MenuSpec", "Redone.");
  // Undo or Redo pressed while a drag or a pull still runs
  inline constexpr const char* undoWait = QT_TRANSLATE_NOOP("MenuSpec", "Finish the change you are making first.");
  inline constexpr Item editSetKey = {"editSetKeyAction", QT_TRANSLATE_NOOP("MenuSpec", "Set key"), "K", ""};
  inline constexpr Item editPasteMirrored = {"editPasteMirroredAction", QT_TRANSLATE_NOOP("MenuSpec", "Paste mirrored"), "Ctrl+Shift+V", ""};
  // WP-12: foot lock on the open animation (src/footlockopen.h); greyed with openFirst or
  // setKeyStopPlaying from the state of the window
  inline constexpr Item editKeepFeetStill = {"editKeepFeetStillAction", QT_TRANSLATE_NOOP("MenuSpec", "Keep the feet still"), "", ""};
  // WP-13: the pose the user made in Aurora's Poser comes back onto this frame (src/aurorapose.h);
  // greyed with openFirst, setKeyStopPlaying, setKeyLocked or the two Aurora reasons below
  // WP-19: the active figure's hand held on a joint of the other figure (src/figureholddialog.h);
  // Expert mode only, greyed with FigureHoldSpec::blocked() from the state of the window
  inline constexpr Item editHoldHand = {"editHoldHandAction", QT_TRANSLATE_NOOP("MenuSpec", "Hold a hand on the other figure..."), "", ""};
  inline constexpr Item editPoseFromAurora = {"editPoseFromAuroraAction", QT_TRANSLATE_NOOP("MenuSpec", "Take the pose from Aurora"), "", ""};
  // WP-23: BPM help for dances (src/beatgrid.h): the beat grid of the open animation, and
  // every key moved to its nearest beat; greyed with openFirst, setKeyStopPlaying and
  // BeatGrid::gridOff from the state of the window
  inline constexpr Item editBeatGrid = {"editBeatGridAction", QT_TRANSLATE_NOOP("MenuSpec", "Beat grid..."), "", ""};
  inline constexpr Item editPutOnBeat = {"editPutOnBeatAction", QT_TRANSLATE_NOOP("MenuSpec", "Put keys on the beat"), "", ""};
  inline constexpr const char* auroraLinkOff = QT_TRANSLATE_NOOP("MenuSpec", "Turn on the live link to Aurora first.");
  inline constexpr const char* auroraNoPoseRead = QT_TRANSLATE_NOOP("MenuSpec", "This Aurora build cannot send poses back.");

  // WP-26: the body shape of your own avatar on the figure (src/bodyshape.h), at the end of
  // View > Body (built in pinglymotionwindow.cpp next to src/viewmenuspec.h's Body menu) after a line; only what the view draws (and the measuring commands measure) changes, kept for the next start
  inline constexpr Item viewBodyShapeFromAurora = {"viewBodyShapeFromAuroraAction", QT_TRANSLATE_NOOP("MenuSpec", "Take the body shape from Aurora"), "", ""};
  inline constexpr Item viewBodyShapeFile = {"viewBodyShapeFileAction", QT_TRANSLATE_NOOP("MenuSpec", "Open a shape file..."), "", ""};
  inline constexpr Item viewBodyShapeDefault = {"viewBodyShapeDefaultAction", QT_TRANSLATE_NOOP("MenuSpec", "Default body shape"), "", ""};
  inline constexpr const char* bodyShapeFromAuroraTip = QT_TRANSLATE_NOOP("MenuSpec", "Gives the figure your Aurora avatar's height and limb lengths.");
  inline constexpr const char* bodyShapeFileTip = QT_TRANSLATE_NOOP("MenuSpec", "Reads a shape saved in a viewer with Appearance to XML.");
  inline constexpr const char* bodyShapeDefaultTip = QT_TRANSLATE_NOOP("MenuSpec", "The figure gets the default Second Life body shape again.");
  // why Take the body shape from Aurora or Default body shape is greyed (MenuSpec::auroraLinkOff too)
  inline constexpr const char* auroraNoShapeRead = QT_TRANSLATE_NOOP("MenuSpec", "This Aurora build cannot send the body shape.");
  inline constexpr const char* bodyShapeIsDefault = QT_TRANSLATE_NOOP("MenuSpec", "The figure has the default body shape already.");
  // the status line
  inline constexpr const char* bodyShapeAsking = QT_TRANSLATE_NOOP("MenuSpec", "Asking Aurora for your body shape...");
  inline constexpr const char* bodyShapeDefaultDone = QT_TRANSLATE_NOOP("MenuSpec", "The figure has the default body shape again.");
  inline constexpr const char* bodyShapeFileTitle = QT_TRANSLATE_NOOP("MenuSpec", "Open a shape file");
  inline constexpr const char* bodyShapeFileFilter = QT_TRANSLATE_NOOP("MenuSpec", "Shape XML (*.xml)");

  // why the Aurora item is greyed: the link is off, or this Aurora build has no "shape-read"
  inline QString bodyShapeFromAuroraBlocked(bool linkConnected, bool canReadShape)
  {
    if (!linkConnected) return QCoreApplication::translate("MenuSpec", auroraLinkOff);
    if (!canReadShape) return QCoreApplication::translate("MenuSpec", auroraNoShapeRead);
    return QString();
  }

  // the named body list (src/bodylist.h) after one more line at the end of View > Body: the bodies
  // by name (one click puts one on the figure), then these two items
  inline constexpr Item viewBodyKeep = {"viewBodyKeepAction", QT_TRANSLATE_NOOP("MenuSpec", "Keep this shape as a body..."), "", ""};
  inline constexpr Item viewBodyList = {"viewBodyListAction", QT_TRANSLATE_NOOP("MenuSpec", "Bodies and hover..."), "", ""};
  inline constexpr const char* bodyKeepTip = QT_TRANSLATE_NOOP("MenuSpec", "Adds this shape to your bodies, with its own hover table.");
  inline constexpr const char* bodyListTip = QT_TRANSLATE_NOOP("MenuSpec", "Rename or remove bodies, and fill in each body's hover table.");
  inline constexpr const char* bodyPickTip = QT_TRANSLATE_NOOP("MenuSpec", "Puts this body's shape on the figure.");
  // the line in the menu while the list is empty, greyed with this tip
  inline constexpr const char* bodyNone = QT_TRANSLATE_NOOP("MenuSpec", "No bodies kept yet");
  inline constexpr const char* bodyNoneTip = QT_TRANSLATE_NOOP("MenuSpec", "Open a shape file, then choose Keep this shape as a body.");
  // why Keep this shape as a body or Bodies and hover is greyed
  inline constexpr const char* bodyKeepNoShape = QT_TRANSLATE_NOOP("MenuSpec", "Open a shape file or take one from Aurora first.");
  inline constexpr const char* bodyKeepFull = QT_TRANSLATE_NOOP("MenuSpec", "The list is full: remove a body in Bodies and hover first.");
  inline constexpr const char* bodyListEmpty = QT_TRANSLATE_NOOP("MenuSpec", "Keep a shape as a body first.");
  inline QString bodyKeepBlocked(bool hasShape, bool alreadyKept, bool listFull)
  {
    if (!hasShape) return QCoreApplication::translate("MenuSpec", bodyKeepNoShape);
    if (!alreadyKept && listFull) return QCoreApplication::translate("MenuSpec", bodyKeepFull);
    return QString();
  }

  // why a control cannot be used right now (design charter P6), not tied to one item
  inline constexpr const char* openFirst = QT_TRANSLATE_NOOP("MenuSpec", "Open an animation first.");
  inline constexpr const char* setKeyPickJoint = QT_TRANSLATE_NOOP("MenuSpec", "Pick a joint first. Click it on the figure or in the list.");
  inline constexpr const char* setKeyStopPlaying = QT_TRANSLATE_NOOP("MenuSpec", "Stop playing first.");
  inline constexpr const char* setKeyLocked = QT_TRANSLATE_NOOP("MenuSpec", "The first frame is locked. Turn off Lock the first frame to set a key.");

  // View: Look from
  inline constexpr Item viewFront = {"viewFrontAction", QT_TRANSLATE_NOOP("MenuSpec", "Front"), "Numpad 1", ""};
  inline constexpr Item viewSide = {"viewSideAction", QT_TRANSLATE_NOOP("MenuSpec", "Side"), "Numpad 3", ""};
  inline constexpr Item viewTop = {"viewTopAction", QT_TRANSLATE_NOOP("MenuSpec", "Top"), "Numpad 7", ""};
  inline constexpr Item viewHome = {"viewHomeAction", QT_TRANSLATE_NOOP("MenuSpec", "Home view"), "0", ""};
  inline constexpr const char* lookFromHeading = QT_TRANSLATE_NOOP("MenuSpec", "Look from");

  // View: Panels
  inline constexpr const char* panelsHeading = QT_TRANSLATE_NOOP("MenuSpec", "Panels");
  inline constexpr Item viewScriptLab = {"viewScriptLabAction", QT_TRANSLATE_NOOP("MenuSpec", "Script Lab"), "Ctrl+Shift+L", ""};
  // built with the Library panel (roadmap item 6, docs/UX_DECISIONS.md 6l)
  inline constexpr Item viewLibrary = {"viewLibraryAction", QT_TRANSLATE_NOOP("MenuSpec", "Library"), "Ctrl+Shift+B", ""};
  inline constexpr Item viewHidePanels = {"viewHidePanelsAction", QT_TRANSLATE_NOOP("MenuSpec", "Hide panels"), "Tab", ""};
  inline constexpr Item viewResetLayout = {"viewResetLayoutAction", QT_TRANSLATE_NOOP("MenuSpec", "Reset layout"), "", ""};
  inline constexpr Item viewNextArea = {"viewNextAreaAction", QT_TRANSLATE_NOOP("MenuSpec", "Next area"), "F6",
    QT_TRANSLATE_NOOP("MenuSpec", "Next area is not built yet. For now use Tab to move between the fields.")};

  // View > Text size: the submenu that holds the three text size items (audit 8 Dec, L1)
  inline constexpr const char* textSizeHeading = QT_TRANSLATE_NOOP("MenuSpec", "Text size");

  // View: look and feel
  inline constexpr Item viewLightTheme = {"viewLightThemeAction", QT_TRANSLATE_NOOP("MenuSpec", "Light theme"), "T", ""};
  inline constexpr Item viewExpertMode = {"viewExpertModeAction", QT_TRANSLATE_NOOP("MenuSpec", "Expert mode"), "Shift+E", ""};
  inline constexpr Item viewTextSize = {"viewTextSizeAction", QT_TRANSLATE_NOOP("MenuSpec", "Text size: %1%"), "Ctrl++", ""};
  // Ctrl++ stops at 200 percent; these two step back (UX decisions, section 8). Ctrl+= and the
  // number pad keys work too (TextSize::biggerKeys, smallerKeys, resetKeys)
  inline constexpr Item viewTextSmaller = {"viewTextSmallerAction", QT_TRANSLATE_NOOP("MenuSpec", "Smaller text"), "Ctrl+-", ""};
  inline constexpr Item viewTextReset = {"viewTextResetAction", QT_TRANSLATE_NOOP("MenuSpec", "Text size back to 100%"), "Ctrl+0", ""};
  // built in UX phase 1d: the Setup dialog (src/setupdialog.*)
  inline constexpr Item viewSetup = {"viewSetupAction", QT_TRANSLATE_NOOP("MenuSpec", "Setup..."), "", ""};

  // Help
  inline constexpr Item helpSetup = {"helpSetupAction", QT_TRANSLATE_NOOP("MenuSpec", "Setup: beginner or experienced, mouse and keys..."), "", ""};
  // built in UX phase 6a: the welcome card (src/welcomedialog.*)
  inline constexpr Item helpWelcome = {"helpWelcomeAction", QT_TRANSLATE_NOOP("MenuSpec", "Show the welcome card again"), "", ""};
  inline constexpr Item helpHints = {"helpHintsAction", QT_TRANSLATE_NOOP("MenuSpec", "Show hints"), "Shift+H", ""};
  // built in UX phase 1d: the Keys and mouse dialog (src/keysmousedialog.*)
  inline constexpr Item helpKeys = {"helpKeysAction", QT_TRANSLATE_NOOP("MenuSpec", "Keys and mouse"), "?", ""};
  // built in UX phase 1d: the Camera and keys dialog (src/camerakeysdialog.*)
  inline constexpr Item helpCamera = {"helpCameraAction", QT_TRANSLATE_NOOP("MenuSpec", "Camera and keys..."), "", ""};
  inline constexpr Item helpCharter = {"helpCharterAction", QT_TRANSLATE_NOOP("MenuSpec", "Show charter principles"), "C",
    QT_TRANSLATE_NOOP("MenuSpec", "The charter overlay is not built yet.")};

  inline constexpr const Item* all[] = {
    &fileNew, &fileExport, &fileClose,
    &editUndo, &editRedo, &editSetKey, &editPasteMirrored, &editKeepFeetStill, &editHoldHand, &editPoseFromAurora, &editBeatGrid, &editPutOnBeat,
    &viewFront, &viewSide, &viewTop, &viewHome,
    &viewScriptLab, &viewLibrary, &viewHidePanels, &viewResetLayout, &viewNextArea,
    &viewLightTheme, &viewExpertMode, &viewTextSize, &viewTextSmaller, &viewTextReset, &viewSetup,
    &helpSetup, &helpWelcome, &helpHints, &helpKeys, &helpCamera, &helpCharter};

  // The top bar (UX phase 1b), left to right as in the mockup: Undo, Redo | Save, Export | Script Lab,
  // Library, Reset layout, Setup, theme. A button with no text shows only its icon; its name is its tip. The tip is the
  // name, then the key, then the reason when it is greyed, then the tip line.
  struct Button
  {
    const char* id;       // object name of the action
    const char* text;     // on the button ("" for an icon only)
    const char* name;     // first line of the tip
    const char* key;      // as the tip shows it ("" for none)
    const char* tipline;  // last line of the tip ("" for none)
    const char* reason;   // why it is greyed for good ("" when it works)
    const char* icon;     // Lucide name
  };

  inline constexpr Button topUndo = {"topUndoAction", "", QT_TRANSLATE_NOOP("MenuSpec", "Undo"), "Ctrl+Z", "",
    editUndo.reason, "undo-2"};
  inline constexpr Button topRedo = {"topRedoAction", "", QT_TRANSLATE_NOOP("MenuSpec", "Redo"), "Ctrl+Shift+Z", "",
    editRedo.reason, "redo-2"};
  inline constexpr Button topSave = {"topSaveAction", QT_TRANSLATE_NOOP("MenuSpec", "Save"), QT_TRANSLATE_NOOP("MenuSpec", "Save"), "Ctrl+S",
    QT_TRANSLATE_NOOP("MenuSpec", "Saves your animation to a file. You can open it again later."), "", "save"};
  inline constexpr Button topExport = {"topExportAction", QT_TRANSLATE_NOOP("MenuSpec", "Export"),
    QT_TRANSLATE_NOOP("MenuSpec", "Export for Second Life"), "Ctrl+Shift+E",
    QT_TRANSLATE_NOOP("MenuSpec", "Saves an .anim file that you upload in Second Life."), "", "upload"};
  inline constexpr Button topScriptLab = {"topScriptLabAction", QT_TRANSLATE_NOOP("MenuSpec", "Script Lab"),
    QT_TRANSLATE_NOOP("MenuSpec", "Script Lab: test RLV and LSL scripts"), "Ctrl+Shift+L",
    QT_TRANSLATE_NOOP("MenuSpec", "Scripts are small programs in Second Life objects. RLV lets them limit the viewer."), "", "flask-conical"};
  inline constexpr Button topLibrary = {"topLibraryAction", QT_TRANSLATE_NOOP("MenuSpec", "Library"),
    QT_TRANSLATE_NOOP("MenuSpec", "Library: ready-made moves to start from"), "Ctrl+Shift+B", "", "", "library-big"};
  // UX-A: always in sight, so a lost or too small panel is one click away from the first layout
  inline constexpr Button topResetLayout = {"topResetLayoutAction", QT_TRANSLATE_NOOP("MenuSpec", "Reset layout"),
    QT_TRANSLATE_NOOP("MenuSpec", "Reset layout"), "",
    QT_TRANSLATE_NOOP("MenuSpec", "Puts all panels back where they were at the first start."), "", "layout-template"};
  inline constexpr Button topSetup = {"topSetupAction", QT_TRANSLATE_NOOP("MenuSpec", "Setup"), QT_TRANSLATE_NOOP("MenuSpec", "Setup"), "",
    QT_TRANSLATE_NOOP("MenuSpec", "Beginner or experienced, mouse and keys habits, theme, text size and hints."),
    viewSetup.reason, "settings"};
  // the theme button shows the sun in the dark theme and the moon in the light theme; its name
  // says what a click does
  inline constexpr Button topTheme = {"topThemeAction", "", QT_TRANSLATE_NOOP("MenuSpec", "Switch theme"), "T", "", "", "sun"};
  inline constexpr const char* themeToLight = QT_TRANSLATE_NOOP("MenuSpec", "Switch to the light theme");
  inline constexpr const char* themeToDark = QT_TRANSLATE_NOOP("MenuSpec", "Switch to the dark theme");

  inline constexpr const Button* topBar[] = {&topUndo, &topRedo, &topSave, &topExport, &topScriptLab, &topLibrary, &topResetLayout, &topSetup, &topTheme};
  // a divider stands after the second and the fourth button
  inline constexpr int topBarDividers[] = {2, 4};

  inline QString text(const Item& item)
  {
    return QCoreApplication::translate("MenuSpec", item.text);
  }

  inline QString reason(const Item& item)
  {
    return QCoreApplication::translate("MenuSpec", item.reason);
  }

  inline QString text(const Button& button)
  {
    return QCoreApplication::translate("MenuSpec", button.text);
  }

  inline QString name(const Button& button)
  {
    return QCoreApplication::translate("MenuSpec", button.name);
  }

  inline QString reason(const Button& button)
  {
    return QCoreApplication::translate("MenuSpec", button.reason);
  }

  inline QString tipline(const Button& button)
  {
    return QCoreApplication::translate("MenuSpec", button.tipline);
  }

  // the tip of a button: name and key, then why it is greyed (when it is), then the tip line
  inline QString tip(const Button& button, const QString& shownName, const QString& why)
  {
    QString out = shownName;
    if (button.key[0]) out += QStringLiteral("  (") + QLatin1String(button.key) + QLatin1Char(')');
    if (!why.isEmpty()) out += QLatin1Char('\n') + why;
    if (button.tipline[0]) out += QLatin1Char('\n') + tipline(button);
    return out;
  }

  // what the menu shows: "text<TAB>key", the part after the tab is drawn at the right
  inline QString label(const Item& item, const QString& shownText)
  {
    return item.key[0] ? shownText + QLatin1Char('\t') + QLatin1String(item.key) : shownText;
  }
}

#endif
