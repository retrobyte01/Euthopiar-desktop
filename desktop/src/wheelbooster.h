#pragma once

#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QQuickWindow>
#include <QWheelEvent>

// Scales mouse wheel and touchpad scroll deltas on the main QQuickWindow
// before Qt Quick delivers them to Flickable/ListView/GridView items.
// Unlike attaching WheelHandler inside every Flickable, this preserves
// native kinetic scrolling, touchpad momentum, ScrollBar sync, and
// vertical wheel passthrough over horizontal carousels.
class WheelBooster : public QObject {
public:
    explicit WheelBooster(qreal multiplier = 2.0, QObject *parent = nullptr)
        : QObject(parent), m_multiplier(multiplier) {}

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override {
        if (m_boosting || ev->type() != QEvent::Wheel)
            return false;
        auto *window = qobject_cast<QQuickWindow *>(obj);
        if (!window)
            return false;
        auto *we = static_cast<QWheelEvent *>(ev);
        if ((we->modifiers() & Qt::ControlModifier) || we->phase() == Qt::ScrollEnd)
            return false;
        if (we->pixelDelta().isNull() && we->angleDelta().isNull())
            return false;

        QWheelEvent boosted(
            we->position(),
            we->globalPosition(),
            we->pixelDelta() * m_multiplier,
            we->angleDelta() * m_multiplier,
            we->buttons(),
            we->modifiers(),
            we->phase(),
            we->inverted(),
            we->source(),
            we->pointingDevice());
        boosted.setTimestamp(we->timestamp());
        boosted.setAccepted(false);
        m_boosting = true;
        QCoreApplication::sendEvent(window, &boosted);
        m_boosting = false;
        we->setAccepted(boosted.isAccepted());
        return true;
    }

private:
    qreal m_multiplier;
    bool m_boosting = false;
};
