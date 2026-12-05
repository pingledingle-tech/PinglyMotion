/*
 * PinglyMotion - a control's least height that never cuts its text
 *
 * A control given a least height in pixels (a design token such as
 * Theme::Size::controlDefault, docs/DESIGN_SYSTEM.md) with setMinimumHeight()
 * keeps exactly that height when its window gets low: Qt then trusts the
 * number over the text. At 200 percent text the words of a 32 pixel button
 * need 38 pixels, so they were cut when a dialog was dragged smaller (WP-29).
 * TextRoom::minimumHeight() gives the control the token or the height its
 * text needs, whichever is more, and again each time the text size, the font
 * or the style changes.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef TEXTROOM_H
#define TEXTROOM_H

#include <QEvent>
#include <QObject>
#include <QWidget>

#include <algorithm>

namespace TextRoom
{
  namespace Detail
  {
    // set as the object name of the keeper, so a second call finds and updates the first
    inline const char* keeperName() { return "textRoomKeeper"; }

    class Keeper : public QObject
    {
    public:
      Keeper(QWidget* widget,int base) : QObject(widget), m_widget(widget), m_base(base)
      {
        setObjectName(QString::fromLatin1(keeperName()));
        widget->installEventFilter(this);
        apply();
      }
      void setBase(int base) { m_base=base; apply(); }
      bool eventFilter(QObject* watched,QEvent* event) override
      {
        if (watched==m_widget && !m_inside)
          switch (event->type())
          {
            case QEvent::FontChange:
            case QEvent::StyleChange:
            case QEvent::Polish:
            {
              // the widget forgets its old size hint when it handles the event itself, so it
              // handles it first; then its new hint is measured (a hint measured before kept a
              // dialog taller after Ctrl+0)
              m_inside=true;
              static_cast<QObject*>(m_widget)->event(event);
              m_inside=false;
              apply();
              return true;
            }
            default:
              break;
          }
        return false;
      }
    private:
      void apply()
      {
        const int height=std::max(m_base,m_widget->minimumSizeHint().height());
        if (m_widget->minimumHeight()!=height) m_widget->setMinimumHeight(height);
      }
      QWidget* m_widget;
      int m_base;
      bool m_inside=false;
    };
  }

  // The widget's least height: `base` pixels, or what its text needs at the current text size
  // when that is more.
  inline void minimumHeight(QWidget* widget,int base)
  {
    if (!widget) return;
    for (QObject* child : widget->children())
      if (child->objectName()==QLatin1String(Detail::keeperName()))
      {
        static_cast<Detail::Keeper*>(child)->setBase(base);
        return;
      }
    new Detail::Keeper(widget,base);
  }
}

#endif
