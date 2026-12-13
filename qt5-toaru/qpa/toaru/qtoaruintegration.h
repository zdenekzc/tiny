// QPA plugin for ToaruOS/Yutani with the client-side decoration library.
//
// The Yutani window's backing buffer is used directly as the Qt backing store
// (content area below the title bar).  libtoaru_decorations draws the title
// bar with the usual buttons and implements dragging, edge resizing and
// double-click maximize; the server-side resize protocol is handled here.
#pragma once

#include <qpa/qplatformintegration.h>
#include <qpa/qplatformscreen.h>
#include <qpa/qplatformwindow.h>
#include <qpa/qplatformbackingstore.h>
#include <qpa/qplatformcursor.h>

#include <QtCore/qhash.h>
#include <QtCore/qsize.h>
#include <QtGui/qimage.h>
#include <QtGui/qregion.h>

extern "C" {
#include <toaru/yutani.h>
#include <toaru/graphics.h>
#include <toaru/decorations.h>
}

class QSocketNotifier;
class QTimer;
class QBasicFontDatabase;

class QToaruIntegration;
class QToaruWindow;
class QToaruBackingStore;

class QToaruCursor : public QPlatformCursor
{
public:
    explicit QToaruCursor(QToaruIntegration *integration)
        : m_integration(integration) {}
    void changeCursor(QCursor *cursor, QWindow *window) override;

private:
    QToaruIntegration *m_integration;
};

class QToaruScreen : public QPlatformScreen
{
public:
    explicit QToaruScreen(const QRect &geometry);
    QRect geometry() const override { return m_geometry; }
    int depth() const override { return 32; }
    QImage::Format format() const override { return QImage::Format_ARGB32_Premultiplied; }
    QSizeF physicalSize() const override;
    QString name() const override { return QStringLiteral("toaru"); }
    QPlatformCursor *cursor() const override { return m_cursor; }
    void setPlatformCursor(QPlatformCursor *cursor) { m_cursor = cursor; }
private:
    QRect m_geometry;
    QPlatformCursor *m_cursor = nullptr;
};

class QToaruIntegration : public QPlatformIntegration
{
public:
    explicit QToaruIntegration(const QStringList &parameters);
    ~QToaruIntegration() override;

    bool hasCapability(Capability cap) const override;
    QPlatformWindow *createPlatformWindow(QWindow *window) const override;
    QPlatformBackingStore *createPlatformBackingStore(QWindow *window) const override;
    QPlatformFontDatabase *fontDatabase() const override;
    QAbstractEventDispatcher *createEventDispatcher() const override;
    void initialize() override;

    yutani_t *server() const { return m_server; }
    QToaruScreen *screen() const { return m_screen; }
    void setTopHeight(int top) { m_topHeight = top; }

    QToaruWindow *windowFor(yutani_wid_t wid) const { return m_windows.value(wid); }
    void registerWindow(yutani_wid_t wid, QToaruWindow *window) { m_windows.insert(wid, window); }
    void unregisterWindow(yutani_wid_t wid) { m_windows.remove(wid); }

    void processEvents();
    void requestClose(QToaruWindow *window);
    void redrawDecorations();

private:
    yutani_t *m_server = nullptr;
    QToaruScreen *m_screen = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    QTimer *m_pollTimer = nullptr;
    QBasicFontDatabase *m_fontDatabase = nullptr;
    QToaruCursor *m_cursor = nullptr;
    QHash<yutani_wid_t, QToaruWindow *> m_windows;
    int m_topHeight = 33;
};

class QToaruWindow : public QPlatformWindow
{
public:
    QToaruWindow(QWindow *window, QToaruIntegration *integration);
    ~QToaruWindow() override;

    void setGeometry(const QRect &rect) override;
    QRect geometry() const override;
    void setVisible(bool visible) override;
    void setWindowTitle(const QString &title) override;
    void setWindowState(Qt::WindowState state) override;
    void raise() override;
    void requestActivateWindow() override;
    bool isActive() const override { return m_active; }
    bool isExposed() const override { return m_visible; }
    void windowEvent(QEvent *event) override;
    QPoint mapToGlobal(const QPoint &pos) const override;
    QPoint mapFromGlobal(const QPoint &pos) const override;

    yutani_window_t *handle() const { return m_window; }
    yutani_t *server() const { return m_integration->server(); }
    int leftMargin() const { return m_left; }
    int topMargin() const { return m_top; }
    int rightMargin() const { return m_right; }
    int bottomMargin() const { return m_bottom; }
    QRect contentRect() const;
    void renderDecorations();
    void applyResizeOffer(uint32_t totalWidth, uint32_t totalHeight, uint32_t flags);
    void handleMouse(const struct yutani_msg_window_mouse_event *me);
    void applyMove(int x, int y) { m_frameX = x; m_frameY = y; }
    void handleKey(const struct yutani_msg_key_event *ke);
    void setActive(bool active);
    void applyCursorShape(Qt::CursorShape shape);
    void restoreCursor();

    void setBackingStore(QToaruBackingStore *store) { m_backing = store; }
    QToaruBackingStore *backingStore() const { return m_backing; }

private:
    void ensureWindow();
    void hideWindow();
    uint32_t createFlags() const;
    QToaruIntegration *m_integration = nullptr;
    yutani_window_t *m_window = nullptr;
    int m_left = 1, m_top = 28, m_right = 1, m_bottom = 1;
    int m_frameX = 0, m_frameY = 0;
    QSize m_contentSize;
    QRect m_pendingGeometry;
    QString m_title;
    Qt::CursorShape m_cursorShape = Qt::ArrowCursor;
    bool m_decorated = true;
    bool m_popup = false;
    bool m_tooltip = false;
    bool m_splash = false;
    bool m_dialog = false;
    bool m_visible = false;
    bool m_active = false;
    bool m_advertised = false;
    bool m_tiled = false;
    bool m_minimized = false;
    bool m_mouseInContent = false;
    QToaruBackingStore *m_backing = nullptr;
};

class QToaruBackingStore : public QPlatformBackingStore
{
public:
    QToaruBackingStore(QWindow *window, QToaruWindow *platformWindow);
    QPaintDevice *paintDevice() override;
    void flush(QWindow *window, const QRegion &region, const QPoint &offset) override;
    void resize(const QSize &size, const QRegion &staticContents) override;

private:
    void rebuildImage();
    QToaruWindow *m_platformWindow = nullptr;
    QImage m_image;
    QSize m_size;
};
