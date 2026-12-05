/*
 * PinglyMotion - the Face tab of the Joints panel (WP-27 parts 2 and 3)
 *
 * Built from the mockup (docs/mockup/index.html, Joints panel, Face tab). Above
 * the list of face joints, which stays below it, the Face tab shows:
 *
 *  - "Face" and that both sides of the face change together (the expressions
 *    have their own left and right, so the Left / Right / Mirror switch does
 *    not apply to them);
 *  - what the face shows on this frame, one line per part: "Mouth: Smile,
 *    60 percent", "Eyes: open", "Brows: neutral", "Look: ahead", or "Whole face:
 *    Happy" and "Look: ..." when a mood matches;
 *  - the 28 ready-made expressions of src/facepose.* as tiles, grouped by part
 *    (Mouth, Eyes, Brows, Look, Whole face), one Tab stop: the arrow keys move,
 *    Enter or Space picks; a tile is ticked while its part shows it;
 *  - Strength (0 to 100): the share of the way each joint turns; moving it
 *    changes the expression picked last, while its part still shows it;
 *  - The face over time: Blink here (one blink from this frame), Blink every
 *    few seconds and Look at the camera (both over the loop);
 *  - Reset face (every face joint of this frame back to neutral).
 *
 * The panel does not change the animation. The window tells it what is true
 * (setState) and the panel asks for changes: changeRequested (joints on this
 * frame, a key at once, as the Hands tab) and overTimeRequested (blinks and the
 * eyes over a range of frames, which the window makes with FacePose).
 *
 * One table (FaceSpec) for the widget and for tests/facetab, which checks
 * every text exactly and against the mockup.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef FACETAB_H
#define FACETAB_H

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>
#include <QVector3D>
#include <QVector>
#include <QWidget>

#include "facepose.h"

class QFrame;
class QLabel;
class QPushButton;
class QSlider;

namespace FaceSpec
{
  inline QString tr2(const char* text) { return QCoreApplication::translate("FacePanel", text); }

  inline constexpr const char* title = QT_TRANSLATE_NOOP("FacePanel", "Face");
  inline constexpr const char* bothSides = QT_TRANSLATE_NOOP("FacePanel", "Both sides of the face change together.");

  // what the face shows: one line per part
  inline constexpr const char* partNames[FacePose::partCount] = {
    QT_TRANSLATE_NOOP("FacePanel", "Mouth"), QT_TRANSLATE_NOOP("FacePanel", "Eyes"), QT_TRANSLATE_NOOP("FacePanel", "Brows"),
    QT_TRANSLATE_NOOP("FacePanel", "Look")};
  inline constexpr const char* moodName = QT_TRANSLATE_NOOP("FacePanel", "Whole face");
  inline constexpr const char* partLine = QT_TRANSLATE_NOOP("FacePanel", "%1: %2");
  inline constexpr const char* withStrength = QT_TRANSLATE_NOOP("FacePanel", "%1, %2 percent");
  inline constexpr const char* neutralWords[FacePose::partCount] = {
    QT_TRANSLATE_NOOP("FacePanel", "neutral"), QT_TRANSLATE_NOOP("FacePanel", "open"), QT_TRANSLATE_NOOP("FacePanel", "neutral"),
    QT_TRANSLATE_NOOP("FacePanel", "ahead")};
  inline constexpr const char* own = QT_TRANSLATE_NOOP("FacePanel", "your own");

  inline constexpr const char* hint = QT_TRANSLATE_NOOP("FacePanel", "Pick an expression for each part of the face. Parts add up: a smile and closed eyes can stand on the same frame.");
  inline constexpr const char* openFirst = QT_TRANSLATE_NOOP("FacePanel", "Open an animation first. Then shape the face here.");
  inline constexpr const char* openWhy = QT_TRANSLATE_NOOP("FacePanel", "Open an animation first.");

  inline constexpr const char* tilesHeading = QT_TRANSLATE_NOOP("FacePanel", "Ready-made expressions");
  inline constexpr const char* tileTip = QT_TRANSLATE_NOOP("FacePanel", "Changes that part of the face on this frame. A key is set at once.");
  inline constexpr const char* tileKey = QT_TRANSLATE_NOOP("FacePanel", "Enter or Space");
  inline constexpr const char* tilesKeys = QT_TRANSLATE_NOOP("FacePanel", "Arrow keys move. Enter or Space picks.");
  inline constexpr const char* tileName = QT_TRANSLATE_NOOP("FacePanel", "%1 (%2)");

  inline constexpr const char* strengthHeading = QT_TRANSLATE_NOOP("FacePanel", "Strength");
  inline constexpr const char* strengthName = QT_TRANSLATE_NOOP("FacePanel", "Strength: from neutral to the full expression");
  inline constexpr const char* strengthTip = QT_TRANSLATE_NOOP("FacePanel", "Moving it changes the expression you picked last on this frame.");
  inline constexpr const char* strengthKeys = QT_TRANSLATE_NOOP("FacePanel", "Arrow keys");
  inline constexpr const char* percent = QT_TRANSLATE_NOOP("FacePanel", "%1 percent");
  inline constexpr const char* scaleNeutral = QT_TRANSLATE_NOOP("FacePanel", "Neutral");
  inline constexpr const char* scaleFull = QT_TRANSLATE_NOOP("FacePanel", "Full");

  inline constexpr const char* timeHeading = QT_TRANSLATE_NOOP("FacePanel", "The face over time");
  inline constexpr const char* rangeLine = QT_TRANSLATE_NOOP("FacePanel", "Frames %1 to %2: the loop.");
  inline constexpr const char* blinkHere = QT_TRANSLATE_NOOP("FacePanel", "Blink here");
  inline constexpr const char* blinkHereTip = QT_TRANSLATE_NOOP("FacePanel", "One blink that starts at this frame: closed, then open again.");
  inline constexpr const char* blinkHereWhy = QT_TRANSLATE_NOOP("FacePanel", "Too close to the end for a blink.");
  inline constexpr const char* blinkRepeat = QT_TRANSLATE_NOOP("FacePanel", "Blink every few seconds");
  inline constexpr const char* blinkRepeatTip = QT_TRANSLATE_NOOP("FacePanel", "Blinks about every 4 seconds in the loop, a little irregular so the face looks alive.");
  inline constexpr const char* blinkRepeatWhy = QT_TRANSLATE_NOOP("FacePanel", "The loop is too short for blinks spread over time.");
  inline constexpr const char* lookCamera = QT_TRANSLATE_NOOP("FacePanel", "Look at the camera");
  inline constexpr const char* lookCameraTip = QT_TRANSLATE_NOOP("FacePanel", "The eyes stay on a point straight ahead in the loop, also when the head turns.");

  inline constexpr const char* resetFace = QT_TRANSLATE_NOOP("FacePanel", "Reset face");
  inline constexpr const char* resetTip = QT_TRANSLATE_NOOP("FacePanel", "Every face joint of this frame back to neutral. Undo brings it back.");
  inline constexpr const char* resetWhy = QT_TRANSLATE_NOOP("FacePanel", "The face is not changed on this frame.");

  // the status line after a change (the window adds where the keys went)
  inline constexpr const char* picked = QT_TRANSLATE_NOOP("FacePanel", "%1, %2 percent.");
  inline constexpr const char* pickedNeutral = QT_TRANSLATE_NOOP("FacePanel", "%1.");
  inline constexpr const char* resetDone = QT_TRANSLATE_NOOP("FacePanel", "Face back to neutral.");
  inline constexpr const char* blinkDone = QT_TRANSLATE_NOOP("FacePanel", "Blink at frames %1 to %2.");
  inline constexpr const char* blinksDone = QT_TRANSLATE_NOOP("FacePanel", "%1 blinks from frame %2 to %3.");
  inline constexpr const char* lookDone = QT_TRANSLATE_NOOP("FacePanel", "The eyes look at the camera from frame %1 to %2.");
  inline constexpr const char* lookPartly = QT_TRANSLATE_NOOP("FacePanel", "On %1 of the keys the camera is further to the side than the eyes can turn.");
  inline constexpr const char* keysSet = QT_TRANSLATE_NOOP("FacePanel", "%1 keys set.");

  // the 28 names of src/facepose.cpp, for the translation files (the panel shows
  // the translation of FacePose::Expression::name)
  inline constexpr const char* expressionNames[] = {
    QT_TRANSLATE_NOOP("FacePanel", "Smile"), QT_TRANSLATE_NOOP("FacePanel", "Big smile"), QT_TRANSLATE_NOOP("FacePanel", "Frown"),
    QT_TRANSLATE_NOOP("FacePanel", "Open mouth"), QT_TRANSLATE_NOOP("FacePanel", "Shout"), QT_TRANSLATE_NOOP("FacePanel", "Pout"),
    QT_TRANSLATE_NOOP("FacePanel", "Neutral mouth"), QT_TRANSLATE_NOOP("FacePanel", "Eyes closed"), QT_TRANSLATE_NOOP("FacePanel", "Half closed"),
    QT_TRANSLATE_NOOP("FacePanel", "Wide eyes"), QT_TRANSLATE_NOOP("FacePanel", "Squint"), QT_TRANSLATE_NOOP("FacePanel", "Wink left"),
    QT_TRANSLATE_NOOP("FacePanel", "Wink right"), QT_TRANSLATE_NOOP("FacePanel", "Eyes open"), QT_TRANSLATE_NOOP("FacePanel", "Brows raised"),
    QT_TRANSLATE_NOOP("FacePanel", "Angry brows"), QT_TRANSLATE_NOOP("FacePanel", "Sad brows"), QT_TRANSLATE_NOOP("FacePanel", "Neutral brows"),
    QT_TRANSLATE_NOOP("FacePanel", "Look left"), QT_TRANSLATE_NOOP("FacePanel", "Look right"), QT_TRANSLATE_NOOP("FacePanel", "Look up"),
    QT_TRANSLATE_NOOP("FacePanel", "Look down"), QT_TRANSLATE_NOOP("FacePanel", "Look ahead"), QT_TRANSLATE_NOOP("FacePanel", "Happy"),
    QT_TRANSLATE_NOOP("FacePanel", "Sad"), QT_TRANSLATE_NOOP("FacePanel", "Angry"), QT_TRANSLATE_NOOP("FacePanel", "Surprised"),
    QT_TRANSLATE_NOOP("FacePanel", "Neutral")};
  inline constexpr int expressionCount = int(sizeof(expressionNames) / sizeof(expressionNames[0]));

  // an expression's name as the panel shows it
  QString expressionName(int index);
  // the group of a tile: 0 to 3 the parts, 4 the whole face (a mood)
  int groupOf(int index);
  QString groupName(int group);
  // the lines of "what the face shows"
  QStringList nowLines(const QHash<QString, QVector3D>& face);
  // the expressions that put a part back to neutral (Neutral mouth, Eyes open, ...)
  bool isNeutral(int index);
}

class FaceExpressionTiles : public QWidget
{
  Q_OBJECT

  public:
    explicit FaceExpressionTiles(QWidget* parent = nullptr);

    int count() const { return FaceSpec::expressionCount; }
    void setChecked(const QList<int>& indexes);
    QList<int> checked() const { return m_checked; }
    void setCurrent(int index);
    int current() const { return m_current; }
    int columns() const;
    int columnsFor(int width) const;
    QRect tileRect(int index) const;
    QRect groupRect(int group) const;
    QFont nameFont(bool picked) const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;

  signals:
    void picked(int index);

  protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    bool event(QEvent* event) override;

  private:
    struct Layout
    {
      QVector<QRect> tiles;
      QVector<QRect> groups;
      int height = 0;
    };
    Layout layoutFor(int width) const;
    int indexAt(const QPoint& pos) const;
    int widestWord() const;

    QList<int> m_checked;
    int m_current = 0;
};

class FacePanel : public QWidget
{
  Q_OBJECT

  public:
    enum class OverTime { BlinkHere, BlinkRepeat, LookAtCamera };

    struct State
    {
      bool open = false;          // an animation is open
      QString blocked;            // why nothing can change now (empty: it can); "Open an animation first." when !open
      QString frameBlocked;       // why this frame cannot change (the locked first frame); the loop still can
      QHash<QString, QVector3D> face;  // the face joints at this frame
      int frame = 0;              // this frame, 0-based
      int frames = 1;             // how many frames the animation has
      int first = 0;              // the loop, 0-based
      int last = 0;
      int fps = 30;
      bool hints = true;
    };

    explicit FacePanel(QWidget* parent = nullptr);

    void setState(const State& state);
    const State& state() const { return m_state; }
    int strength() const;
    // a new file: no expression is "picked last" any more
    void forgetPick();

    void applyLook();
    QSize sizeHint() const override;

    // for the tests
    FaceExpressionTiles* tiles() const { return m_tiles; }
    QSlider* strengthSlider() const { return m_strength; }
    QLabel* strengthValue() const { return m_strengthValue; }
    QLabel* nowLine() const { return m_now; }
    QLabel* hintLine() const { return m_hint; }
    QLabel* openLine() const { return m_openLine; }
    QLabel* caption() const { return m_caption; }
    QLabel* rangeLine() const { return m_range; }
    QPushButton* blinkHereButton() const { return m_blinkHere; }
    QPushButton* blinkRepeatButton() const { return m_blinkRepeat; }
    QPushButton* lookButton() const { return m_look; }
    QPushButton* resetButton() const { return m_reset; }
    int lastPick() const { return m_lastPick; }

  signals:
    // joints on this frame: the window makes the keys and shows message plus where they went
    void changeRequested(const FacePose::Writes& writes, const QString& message);
    // blinks or the eyes over frames: the window makes them and shows what it did
    void overTimeRequested(FacePanel::OverTime what);

  protected:
    void changeEvent(QEvent* event) override;

  private:
    void applyFonts();
    void refresh();
    void pick(int index);
    void strengthMoved(int value);
    void resetFace();
    static void setReason(QWidget* widget, bool enabled, const QString& tip, const QString& why);

    State m_state;
    int m_lastPick = -1;
    bool m_refreshing = false;

    QLabel* m_icon = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_caption = nullptr;
    QLabel* m_now = nullptr;
    QLabel* m_hintIcon = nullptr;
    QLabel* m_hint = nullptr;
    QWidget* m_hintRow = nullptr;
    QLabel* m_openIcon = nullptr;
    QLabel* m_openLine = nullptr;
    QWidget* m_openRow = nullptr;
    QList<QFrame*> m_headingBars;
    QLabel* m_tilesHeading = nullptr;
    QLabel* m_tilesCount = nullptr;
    FaceExpressionTiles* m_tiles = nullptr;
    QLabel* m_strengthHeading = nullptr;
    QSlider* m_strength = nullptr;
    QLabel* m_strengthValue = nullptr;
    QLabel* m_scaleNeutral = nullptr;
    QLabel* m_scaleFull = nullptr;
    QLabel* m_timeHeading = nullptr;
    QLabel* m_range = nullptr;
    QPushButton* m_blinkHere = nullptr;
    QPushButton* m_blinkRepeat = nullptr;
    QPushButton* m_look = nullptr;
    QPushButton* m_reset = nullptr;
    QFrame* m_rule = nullptr;
};

#endif
