/*
 * PinglyMotion - the Selected prop page of the Selected joint panel (Mockup 2)
 *
 * While Props is chosen in the Joints panel, the Selected joint panel shows
 * this page instead of the joint's: with no prop picked an empty card
 * ("Selected prop", "Pick a prop in the 3D view or in the list.",
 * PROPED-13 and PROPED-19); with a prop picked its name, the Shape choice
 * (Box, Ring, Cone, Ball, PROPED-23 and PROPED-11, and Mesh, PROPED-29: the
 * shape of a mesh file, WP-10 A1; a mesh prop also shows its file and
 * Choose file, PROPED-30 and PROPED-31, and, when the file is bound to the
 * Second Life skeleton, the switch Bends with the skeleton, PROPED-35 to
 * PROPED-37, WP-10 A2), and number fields for
 * Place (metres), Turn (degrees) and Size (Width, Height, Depth in metres;
 * PROPED-14 to PROPED-16), each row with its axis badge (X red, Y green,
 * Z blue, the letter always shown).
 *
 * The fields follow every drag in the 3D view (setState) and a change in a
 * field is sent on as stateEdited, so the window can put it on the prop and
 * make it one Undo step. The state the page holds keeps the exact inches: a
 * field the user did not touch never rounds its value.
 *
 * Shape fields like Second Life (cut, hollow, twist) are not built: a later job.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef SELECTEDPROPPANEL_H
#define SELECTEDPROPPANEL_H

#include <QWidget>

#include "propedit.h"

class QButtonGroup;
class QCheckBox;
class QDoubleSpinBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QStackedWidget;

namespace SelectedPropSpec
{
  inline QString tr(const char* text) { return QCoreApplication::translate("SelectedPropPanel",text); }

  constexpr const char* heading=QT_TRANSLATE_NOOP("SelectedPropPanel","Selected prop");                      // PROPED-13
  constexpr const char* pickLine=QT_TRANSLATE_NOOP("SelectedPropPanel","Pick a prop in the 3D view or in the list.");  // PROPED-19
  constexpr const char* shapeHeading=QT_TRANSLATE_NOOP("SelectedPropPanel","Shape");                         // PROPED-23
  constexpr const char* placeHeading=QT_TRANSLATE_NOOP("SelectedPropPanel","Place");                         // PROPED-14
  constexpr const char* turnHeading=QT_TRANSLATE_NOOP("SelectedPropPanel","Turn");
  constexpr const char* sizeHeading=QT_TRANSLATE_NOOP("SelectedPropPanel","Size");                           // PROPED-15
  // the four shapes in the mockup's order (PROPED-11) and the program's prop type of each
  // (Prop::PropType: Box 0, Sphere 1, Cone 2, Torus 3)
  constexpr const char* shapes[4]={QT_TRANSLATE_NOOP("SelectedPropPanel","Box"),QT_TRANSLATE_NOOP("SelectedPropPanel","Ring"),
                                   QT_TRANSLATE_NOOP("SelectedPropPanel","Cone"),QT_TRANSLATE_NOOP("SelectedPropPanel","Ball")};
  constexpr int shapeTypes[4]={0,3,2,1};
  // WP-33: the tip of each shape button, in plain words
  constexpr const char* shapeTips[4]={QT_TRANSLATE_NOOP("SelectedPropPanel","Make the prop a box."),
                                      QT_TRANSLATE_NOOP("SelectedPropPanel","Make the prop a ring, like a hoop or a bracelet."),
                                      QT_TRANSLATE_NOOP("SelectedPropPanel","Make the prop a cone."),
                                      QT_TRANSLATE_NOOP("SelectedPropPanel","Make the prop a ball.")};
  // the fifth shape: a mesh file (WP-10 A1, Prop::MeshShape)
  constexpr const char* meshShape=QT_TRANSLATE_NOOP("SelectedPropPanel","Mesh");                            // PROPED-29
  constexpr int meshType=4;
  constexpr const char* chooseMeshFile=QT_TRANSLATE_NOOP("SelectedPropPanel","Choose file");             // PROPED-30
  constexpr const char* meshFileLine=QT_TRANSLATE_NOOP("SelectedPropPanel","File: %1");                     // PROPED-31
  constexpr const char* meshFileMissing=QT_TRANSLATE_NOOP("SelectedPropPanel","File: %1 (cannot be read; shown as a box)");  // PROPED-32
  constexpr const char* chooseMeshTip=QT_TRANSLATE_NOOP("SelectedPropPanel","Pick a .glb, .gltf or .obj file, for example from Blender.");  // PROPED-28
  constexpr const char* chooseMeshTitle=QT_TRANSLATE_NOOP("SelectedPropPanel","Choose a mesh file");        // PROPED-33
  constexpr const char* meshRefused=QT_TRANSLATE_NOOP("SelectedPropPanel","%1 cannot be used as a mesh: %2");  // PROPED-34
  // WP-10 A2: a mesh prop whose file is bound to the Second Life skeleton can be worn
  constexpr const char* wornSwitch=QT_TRANSLATE_NOOP("SelectedPropPanel","Bends with the skeleton");        // PROPED-35
  constexpr const char* wornTip=QT_TRANSLATE_NOOP("SelectedPropPanel","Worn by the figure like rigged clothes in Second Life: it bends with the joints.");  // PROPED-36
  constexpr const char* wornNote=QT_TRANSLATE_NOOP("SelectedPropPanel","Place, Turn and Size are not used while it bends with the skeleton.");  // PROPED-37
  constexpr const char* propAdded=QT_TRANSLATE_NOOP("SelectedPropPanel","%1 added.");                       // PROPED-26
  // the button next to the four shape buttons of the Props tab that adds a mesh prop
  constexpr const char* newMeshProp=QT_TRANSLATE_NOOP("SelectedPropPanel","Mesh file");                       // PROPED-27
  constexpr const char* placeRows[3]={QT_TRANSLATE_NOOP("SelectedPropPanel","Left or right"),
                                      QT_TRANSLATE_NOOP("SelectedPropPanel","Up or down"),
                                      QT_TRANSLATE_NOOP("SelectedPropPanel","Forward or back")};
  constexpr const char* turnRows[3]={QT_TRANSLATE_NOOP("SelectedPropPanel","Tilt forward or back"),
                                     QT_TRANSLATE_NOOP("SelectedPropPanel","Turn left or right"),
                                     QT_TRANSLATE_NOOP("SelectedPropPanel","Lean to the side")};
  constexpr const char* sizeRows[3]={QT_TRANSLATE_NOOP("SelectedPropPanel","Width"),           // PROPED-16
                                     QT_TRANSLATE_NOOP("SelectedPropPanel","Height"),
                                     QT_TRANSLATE_NOOP("SelectedPropPanel","Depth")};
  // WP-33: the tip of each field, in plain words (Place, Turn, Size)
  constexpr const char* placeTips[3]={QT_TRANSLATE_NOOP("SelectedPropPanel","Move the prop to the left or right, in metres."),
                                      QT_TRANSLATE_NOOP("SelectedPropPanel","Move the prop up or down, in metres."),
                                      QT_TRANSLATE_NOOP("SelectedPropPanel","Move the prop forward or back, in metres.")};
  constexpr const char* turnTips[3]={QT_TRANSLATE_NOOP("SelectedPropPanel","Tip the prop forward or back, in degrees."),
                                     QT_TRANSLATE_NOOP("SelectedPropPanel","Turn the prop to the left or right, in degrees."),
                                     QT_TRANSLATE_NOOP("SelectedPropPanel","Tip the prop to one side, in degrees.")};
  constexpr const char* sizeTips[3]={QT_TRANSLATE_NOOP("SelectedPropPanel","How wide the prop is, in metres."),
                                     QT_TRANSLATE_NOOP("SelectedPropPanel","How tall the prop is, in metres."),
                                     QT_TRANSLATE_NOOP("SelectedPropPanel","How deep the prop is, from front to back, in metres.")};
  constexpr const char* metres=QT_TRANSLATE_NOOP("SelectedPropPanel"," m");
  constexpr const char* degrees=QT_TRANSLATE_NOOP("SelectedPropPanel","°");

  // the fields: metres with two decimals and steps of 0.01 m, whole degrees in steps of 5
  // (the mockup's number fields), sizes from 0.02 m (PropEdit::Units::minSizeMetres)
  constexpr int metreDecimals=2;
  constexpr double metreStep=0.01;
  constexpr double placeLimit=1000.0;
  constexpr double sizeLimit=100.0;
  constexpr double degreeStep=5.0;
}

class SelectedPropPanel : public QWidget
{
  Q_OBJECT

  public:
    explicit SelectedPropPanel(QWidget* parent=nullptr);

    // the empty card: no prop picked
    void showNothing();
    // a picked prop: its name, prop type (Prop::PropType) and state
    void showProp(const QString& name,int propType,const PropEdit::State& state);
    bool showingProp() const;
    QString propName() const { return m_name; }

    // the fields follow the prop (no stateEdited)
    void setState(const PropEdit::State& state);
    const PropEdit::State& state() const { return m_state; }
    void setPropType(int propType);
    int propType() const { return m_type; }
    // a mesh prop's file: the name shown under the shapes, and whether it could not be read
    void setMeshFile(const QString& shownName,bool missing);
    QString meshFileText() const;
    QPushButton* chooseMeshButton() const { return m_chooseMesh; }
    // WP-10 A2: Bends with the skeleton, shown for a mesh prop whose file can bend (available);
    // while worn, Place, Turn and Size are switched off with a line that says why (no wornChosen)
    void setWorn(bool available,bool worn);
    QCheckBox* wornSwitchBox() const { return m_worn; }
    bool wornShown() const;

    QDoubleSpinBox* placeField(int axis) const { return m_place[axis]; }
    QDoubleSpinBox* turnField(int axis) const { return m_turn[axis]; }
    QDoubleSpinBox* sizeField(int axis) const { return m_size[axis]; }
    // the shape button of a prop type
    QPushButton* shapeButton(int propType) const;

    void applyLook();

  signals:
    // the user changed a field: the state before and after (inches, degrees)
    void stateEdited(const PropEdit::State& before,const PropEdit::State& after);
    // the user chose another shape (a prop type; never the mesh, see meshFileWanted)
    void shapeChosen(int propType);
    // the user asked for a mesh file: the Mesh shape or Choose file (the window asks for the file;
    // the shape stays as it is until a file was chosen and read)
    void meshFileWanted();
    // the user switched Bends with the skeleton (WP-10 A2)
    void wornChosen(bool worn);

  protected:
    void changeEvent(QEvent* event) override;

  private:
    QWidget* buildNothingPage();
    QWidget* buildPropPage();
    QDoubleSpinBox* addRow(QWidget* parent,QGridLayout* grid,int row,int axis,const char* label,const char* tip);

    QStackedWidget* m_pages=nullptr;
    QLabel* m_nothingIcon=nullptr;
    QLabel* m_nothingHeading=nullptr;
    QLabel* m_nothingLine=nullptr;
    QLabel* m_nameLabel=nullptr;
    QLabel* m_chip=nullptr;
    QList<QLabel*> m_headings;
    QList<QLabel*> m_badges;
    QList<QLabel*> m_rowLabels;
    QPushButton* m_shapes[5]={nullptr,nullptr,nullptr,nullptr,nullptr};
    QWidget* m_meshRow=nullptr;
    QLabel* m_meshFile=nullptr;
    QPushButton* m_chooseMesh=nullptr;
    QCheckBox* m_worn=nullptr;
    QLabel* m_wornNote=nullptr;
    QList<QWidget*> m_placeBoxes;   // the Place, Turn and Size headings and fields
    bool m_wornAvailable=false;
    QButtonGroup* m_shapeGroup=nullptr;
    QDoubleSpinBox* m_place[3]={nullptr,nullptr,nullptr};
    QDoubleSpinBox* m_turn[3]={nullptr,nullptr,nullptr};
    QDoubleSpinBox* m_size[3]={nullptr,nullptr,nullptr};
    QString m_name;
    int m_type=0;
    PropEdit::State m_state;
    bool m_styling=false;
    bool m_typeShown=false;
};

#endif
