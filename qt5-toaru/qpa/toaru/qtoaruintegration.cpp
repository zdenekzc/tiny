// QPA plugin for ToaruOS/Yutani, client-side decorations via libtoaru_decorations.
#include "qtoaruintegration.h"

#include <qpa/qwindowsysteminterface.h>
#include <qpa/qwindowsysteminterface_p.h>

#include <QtCore/qcoreapplication.h>
#include <QtCore/qdebug.h>
#include <QtCore/qfile.h>
#include <QtCore/qsocketnotifier.h>
#include <QtCore/qtimer.h>
#include <QtGui/qcursor.h>
#include <QtGui/qwindow.h>
#include <QtCore/qcoreevent.h>
#include <QtPlatformSupport/private/qbasicfontdatabase_p.h>
#include <QtPlatformSupport/private/qgenericunixeventdispatcher_p.h>
#include <private/qwindow_p.h>

#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

extern "C" {
#include <toaru/kbd.h>
#include <toaru/mouse.h>
}

QT_BEGIN_NAMESPACE

static QToaruIntegration *g_integration = nullptr;

static bool debugEnabled() { return qEnvironmentVariableIsSet("QTOARU_DEBUG"); }

static void qlog(const char *fmt, ...)
{
    if (!debugEnabled()) return;
    FILE *f = fopen("/dev/ttyS0", "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static void toaru_decor_close(yutani_window_t *window)
{
    if (g_integration && window)
        g_integration->requestClose(g_integration->windowFor(window->wid));
}

// ---------------------------------------------------------------------------
// QToaruScreen

QToaruScreen::QToaruScreen(const QRect &geometry) : m_geometry(geometry)
{
}

QSizeF QToaruScreen::physicalSize() const
{
    return QSizeF(m_geometry.width() / 96.0 * 25.4, m_geometry.height() / 96.0 * 25.4);
}

// ---------------------------------------------------------------------------
// Window classification and cursor mapping

// Popups, tooltips, splash screens and explicitly frameless windows must not
// get a Yutani title bar: the client-side decorator would otherwise draw
// minimize/maximize/close buttons on every combo-box dropdown and menu.
static bool isDecoratedWindow(QWindow *window)
{
    const Qt::WindowType type = window->type();
    if (type == Qt::Popup || type == Qt::ToolTip || type == Qt::SplashScreen
            || type == Qt::Desktop || type == Qt::ForeignWindow)
        return false;

    const Qt::WindowFlags flags = window->flags();
    if (flags & Qt::FramelessWindowHint)
        return false;
    if ((flags & Qt::CustomizeWindowHint) && !(flags & Qt::WindowTitleHint))
        return false;

    return true;
}

static int toaruCursorType(Qt::CursorShape shape)
{
    switch (shape) {
    case Qt::IBeamCursor:
        return YUTANI_CURSOR_TYPE_IBEAM;
    case Qt::PointingHandCursor:
        return YUTANI_CURSOR_TYPE_POINT;
    case Qt::SizeVerCursor:
        return YUTANI_CURSOR_TYPE_RESIZE_VERTICAL;
    case Qt::SizeHorCursor:
        return YUTANI_CURSOR_TYPE_RESIZE_HORIZONTAL;
    case Qt::SizeFDiagCursor:
        return YUTANI_CURSOR_TYPE_RESIZE_UP_DOWN;
    case Qt::SizeBDiagCursor:
        return YUTANI_CURSOR_TYPE_RESIZE_DOWN_UP;
    case Qt::SizeAllCursor:
    case Qt::ClosedHandCursor:
    case Qt::OpenHandCursor:
    case Qt::DragMoveCursor:
    case Qt::DragCopyCursor:
    case Qt::DragLinkCursor:
        return YUTANI_CURSOR_TYPE_DRAG;
    case Qt::BlankCursor:
        return YUTANI_CURSOR_TYPE_HIDE;
    default:
        return YUTANI_CURSOR_TYPE_NORMAL;
    }
}

// ---------------------------------------------------------------------------
// QToaruIntegration

QToaruIntegration::QToaruIntegration(const QStringList &parameters)
{
    Q_UNUSED(parameters);
    g_integration = this;

    // The ToaruOS decorator library loads libtoaru_decor-<theme>.so through
    // dlopen; "fancy" is the desktop default and has the usual buttons.
    if (qEnvironmentVariableIsEmpty("WM_THEME"))
        qputenv("WM_THEME", "fancy");

    m_server = yutani_init();
    if (!m_server)
        qFatal("toaru QPA: yutani_init() failed (is the compositor running?)");

    init_decorations();
    decor_set_close_callback(toaru_decor_close);

    const QByteArray theme = qgetenv("WM_THEME");
    m_topHeight = theme.startsWith("simple") ? 24 : 33;

    int sw = int(m_server->display_width);
    int sh = int(m_server->display_height);
    if (sw <= 0 || sh <= 0) { sw = 1024; sh = 768; }
    m_screen = new QToaruScreen(QRect(0, 0, sw, sh));
    m_cursor = new QToaruCursor(this);
    m_screen->setPlatformCursor(m_cursor);
    screenAdded(m_screen, true);

    m_fontDatabase = new QBasicFontDatabase;

    int fd = m_server ? fileno(m_server->sock) : -1;
    qlog("yutani fd=%d", fd);
}

/* Qt 5.6: tasks that need the event dispatcher - socket notifiers and timers -
   must not be set up in the constructor: the application event dispatcher is
   installed only after the platform integration is created (qguiapplication.cpp,
   createEventDispatcher).  They belong in initialize(). */
void QToaruIntegration::initialize()
{
    int fd = m_server ? fileno(m_server->sock) : -1;
    if (fd >= 0) {
        // Do not let child processes inherit the compositor connection: qedit
        // runs tcc and the compiled examples with fork/exec.
        fcntl(fd, F_SETFD, FD_CLOEXEC);
        m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read);
        QObject::connect(m_notifier, &QSocketNotifier::activated, m_notifier,
                         [this](int) { processEvents(); });
    }
    // Safety net: some ToaruOS/Yutani versions do not wake a poll() on the
    // compositor socket reliably, so also drain it from the event loop.
    m_pollTimer = new QTimer;
    m_pollTimer->setInterval(10);
    QObject::connect(m_pollTimer, &QTimer::timeout, m_pollTimer, [this] { processEvents(); });
    m_pollTimer->start();

    if (qEnvironmentVariableIsSet("QTOARU_SELFTEST")) {
        QTimer::singleShot(3000, m_pollTimer, [this] {
            qlog("selftest timer, windows=%d", m_windows.size());
            for (QToaruWindow *w : m_windows) {
                if (w->handle()) {
                    qlog("selftest: maximize wid=%u", w->handle()->wid);
                    yutani_special_request(m_server, w->handle(), YUTANI_SPECIAL_REQUEST_MAXIMIZE);
                    break;
                }
            }
        });
    }
}

QToaruIntegration::~QToaruIntegration()
{
    delete m_pollTimer;
    m_pollTimer = nullptr;
    delete m_notifier;
    m_notifier = nullptr;
    delete m_fontDatabase;
    m_fontDatabase = nullptr;
    if (m_screen)
        m_screen->setPlatformCursor(nullptr);
    delete m_cursor;
    m_cursor = nullptr;
    m_server = nullptr;
    g_integration = nullptr;
}

bool QToaruIntegration::hasCapability(Capability cap) const
{
    return QPlatformIntegration::hasCapability(cap);
}

QPlatformWindow *QToaruIntegration::createPlatformWindow(QWindow *window) const
{
    qlog("createPlatformWindow title='%s' type=%d flags=%x geom=%d,%d %dx%d",
         window->title().toUtf8().constData(), int(window->type()), int(window->flags()),
         window->x(), window->y(), window->width(), window->height());
    return new QToaruWindow(window, const_cast<QToaruIntegration *>(this));
}

QPlatformBackingStore *QToaruIntegration::createPlatformBackingStore(QWindow *window) const
{
    QToaruWindow *pw = static_cast<QToaruWindow *>(window->handle());
    return new QToaruBackingStore(window, pw);
}

QPlatformFontDatabase *QToaruIntegration::fontDatabase() const
{
    return m_fontDatabase;
}

QAbstractEventDispatcher *QToaruIntegration::createEventDispatcher() const
{
    return createUnixEventDispatcher();
}

void QToaruIntegration::requestClose(QToaruWindow *window)
{
    if (window && window->window())
        QWindowSystemInterface::handleCloseEvent(window->window());
}

void QToaruIntegration::redrawDecorations()
{
    for (QToaruWindow *window : m_windows)
        window->renderDecorations();
}

void QToaruIntegration::processEvents()
{
    size_t queued = yutani_query(m_server);
    if (queued > 0)
        qlog("query=%zu", queued);
    while (yutani_msg_t *msg = yutani_poll_async(m_server)) {
        yutani_wid_t wid = 0;
        switch (msg->type) {
        case YUTANI_MSG_KEY_EVENT:
            wid = reinterpret_cast<struct yutani_msg_key_event *>(msg->data)->wid;
            break;
        case YUTANI_MSG_WINDOW_MOUSE_EVENT:
            wid = reinterpret_cast<struct yutani_msg_window_mouse_event *>(msg->data)->wid;
            break;
        case YUTANI_MSG_WINDOW_CLOSE:
            wid = reinterpret_cast<struct yutani_msg_window_close *>(msg->data)->wid;
            break;
        case YUTANI_MSG_WINDOW_FOCUS_CHANGE:
            wid = reinterpret_cast<struct yutani_msg_window_focus_change *>(msg->data)->wid;
            break;
        case YUTANI_MSG_WINDOW_MOVE:
            wid = reinterpret_cast<struct yutani_msg_window_move *>(msg->data)->wid;
            break;
        case YUTANI_MSG_RESIZE_OFFER:
            wid = reinterpret_cast<struct yutani_msg_window_resize *>(msg->data)->wid;
            break;
        default:
            break;
        }
        QToaruWindow *window = wid ? windowFor(wid) : nullptr;
        qlog("msg type=%x wid=%u window=%p", msg->type, wid, (void *)window);

        // Decorations first: title drag, buttons, resize edges, focus redraw.
        if (window) {
            int decor = decor_handle_event_flags(m_server, msg,
                    DECOR_HANDLE_CONTEXT_MENU | DECOR_HANDLE_WINDOW_FOCUS);
            qlog("  decor result=%d", decor);
            if (decor == DECOR_REDRAW)
                redrawDecorations();
        }

        switch (msg->type) {
        case YUTANI_MSG_KEY_EVENT:
            if (window)
                window->handleKey(reinterpret_cast<struct yutani_msg_key_event *>(msg->data));
            break;
        case YUTANI_MSG_WINDOW_MOUSE_EVENT:
            if (window)
                window->handleMouse(reinterpret_cast<struct yutani_msg_window_mouse_event *>(msg->data));
            break;
        case YUTANI_MSG_WINDOW_CLOSE:
            if (window)
                QWindowSystemInterface::handleCloseEvent(window->window());
            break;
        case YUTANI_MSG_WINDOW_FOCUS_CHANGE:
            if (window)
                window->setActive(reinterpret_cast<struct yutani_msg_window_focus_change *>(msg->data)->focused != 0);
            break;
        case YUTANI_MSG_WINDOW_MOVE: {
            if (window) {
                struct yutani_msg_window_move *wm =
                        reinterpret_cast<struct yutani_msg_window_move *>(msg->data);
                qlog("  window move frame=%d,%d", wm->x, wm->y);
                window->applyMove(wm->x, wm->y);
                QWindowSystemInterface::handleGeometryChange(window->window(), window->contentRect());
            }
            break;
        }
        case YUTANI_MSG_RESIZE_OFFER: {
            if (window) {
                struct yutani_msg_window_resize *wr =
                        reinterpret_cast<struct yutani_msg_window_resize *>(msg->data);
                window->applyResizeOffer(wr->width, wr->height, wr->flags);
            }
            break;
        }
        case YUTANI_MSG_SESSION_END:
            QCoreApplication::quit();
            break;
        default:
            break;
        }
        free(msg);
    }
}

// ---------------------------------------------------------------------------
// Key mapping (same keycodes as the Qt 4.4.3 cmfb backend)

static int toaruToQtKey(kbd_key_t keycode, unsigned char ch, bool ctrl)
{
    if (ctrl && ch >= 1 && ch <= 26)
        return Qt::Key_A + ch - 1;

    switch (keycode) {
    case KEY_ESCAPE: return Qt::Key_Escape;
    case KEY_BACKSPACE: return Qt::Key_Backspace;
    case KEY_CTRL_I: return ctrl ? Qt::Key_I : Qt::Key_Tab;
    case KEY_CTRL_J: return ctrl ? Qt::Key_J : Qt::Key_Return;
    case KEY_CTRL_M: return ctrl ? Qt::Key_M : Qt::Key_Return;
    case KEY_ARROW_LEFT: return Qt::Key_Left;
    case KEY_ARROW_UP: return Qt::Key_Up;
    case KEY_ARROW_RIGHT: return Qt::Key_Right;
    case KEY_ARROW_DOWN: return Qt::Key_Down;
    case KEY_HOME: return Qt::Key_Home;
    case KEY_END: return Qt::Key_End;
    case KEY_DEL: return Qt::Key_Delete;
    case KEY_INSERT: return Qt::Key_Insert;
    case KEY_PAGE_UP: return Qt::Key_PageUp;
    case KEY_PAGE_DOWN: return Qt::Key_PageDown;
    case KEY_F1: case KEY_F2: case KEY_F3: case KEY_F4: case KEY_F5: case KEY_F6:
    case KEY_F7: case KEY_F8: case KEY_F9: case KEY_F10: case KEY_F11: case KEY_F12:
        return Qt::Key_F1 + int(keycode - KEY_F1);
    case KEY_LEFT_SHIFT: case KEY_RIGHT_SHIFT: return Qt::Key_Shift;
    case KEY_LEFT_CTRL: case KEY_RIGHT_CTRL: return Qt::Key_Control;
    case KEY_LEFT_ALT: case KEY_RIGHT_ALT: return Qt::Key_Alt;
    default: break;
    }

    if (ch == 9) return Qt::Key_Tab;
    if (ch == 10 || ch == 13) return Qt::Key_Return;
    if (ch >= 'a' && ch <= 'z') return Qt::Key_A + (ch - 'a');
    if (ch >= 'A' && ch <= 'Z') return Qt::Key_A + (ch - 'A');
    if (ch >= '0' && ch <= '9') return Qt::Key_0 + (ch - '0');
    if (ch > 0 && ch < 128) return int(ch);
    return 0;
}

static Qt::KeyboardModifiers toaruMods(kbd_mod_t mods)
{
    Qt::KeyboardModifiers out;
    if (mods & (KEY_MOD_LEFT_SHIFT | KEY_MOD_RIGHT_SHIFT)) out |= Qt::ShiftModifier;
    if (mods & (KEY_MOD_LEFT_CTRL | KEY_MOD_RIGHT_CTRL)) out |= Qt::ControlModifier;
    if (mods & (KEY_MOD_LEFT_ALT | KEY_MOD_RIGHT_ALT)) out |= Qt::AltModifier;
    return out;
}

// ---------------------------------------------------------------------------
// QToaruWindow

QToaruWindow::QToaruWindow(QWindow *window, QToaruIntegration *integration)
    : QPlatformWindow(window), m_integration(integration)
{
    m_dialog = window->type() == Qt::Dialog || window->type() == Qt::Sheet;
    m_popup = window->type() == Qt::Popup;
    m_tooltip = window->type() == Qt::ToolTip;
    m_splash = window->type() == Qt::SplashScreen;
    m_decorated = isDecoratedWindow(window);

    if (!m_decorated) {
        // No title bar, no borders: the whole Yutani window is Qt content.
        m_left = m_right = m_top = m_bottom = 0;
    } else {
        const QByteArray theme = qgetenv("WM_THEME");
        const bool simple = theme.startsWith("simple");
        if (simple) {
            m_left = m_right = m_bottom = 1;
            m_top = 24;
        } else {
            m_left = m_right = m_bottom = 6;
            m_top = 33;
        }
    }

    QRect requested = window->geometry();
    if (requested.width() <= 0) requested.setWidth(640);
    if (requested.height() <= 0) requested.setHeight(480);
    m_pendingGeometry = requested;
    m_contentSize = requested.size();

    m_title = window->title();
    if (m_title.isEmpty())
        m_title = QStringLiteral("Qt Application");
}

// Yutani window creation flags.  Native ToaruOS menus use NO_ANIMATION and
// DISALLOW_DRAG/RESIZE; dialogs use the squeeze animation and are parented to
// their owner so the desktop keeps the pair associated.
uint32_t QToaruWindow::createFlags() const
{
    uint32_t flags = 0;

    if (m_popup) {
        flags |= YUTANI_WINDOW_FLAG_NO_ANIMATION
               | YUTANI_WINDOW_FLAG_DISALLOW_DRAG
               | YUTANI_WINDOW_FLAG_DISALLOW_RESIZE;
    } else if (m_tooltip) {
        flags |= YUTANI_WINDOW_FLAG_NO_ANIMATION
               | YUTANI_WINDOW_FLAG_DISALLOW_DRAG
               | YUTANI_WINDOW_FLAG_DISALLOW_RESIZE
               | YUTANI_WINDOW_FLAG_NO_STEAL_FOCUS;
    } else if (m_splash) {
        flags |= YUTANI_WINDOW_FLAG_NO_ANIMATION
               | YUTANI_WINDOW_FLAG_NO_STEAL_FOCUS;
    }

    if (m_dialog)
        flags |= YUTANI_WINDOW_FLAG_DIALOG_ANIMATION;

    return flags;
}

static yutani_window_t *transientParentHandle(QWindow *window)
{
    QWindow *parent = window->transientParent();
    if (!parent || !parent->handle())
        return nullptr;
    return static_cast<QToaruWindow *>(parent->handle())->handle();
}

// Qt creates a couple of hidden helper QWindows (desktop/foreign windows)
// before the real top-level window.  Creating a Yutani window for those made
// stray decorated "Qt Application" windows, so the real window is created
// lazily on the first show().
void QToaruWindow::ensureWindow()
{
    if (m_window)
        return;

    uint32_t flags = createFlags();
    yutani_window_t *parent = nullptr;
    if (m_popup || m_tooltip || m_dialog) {
        parent = transientParentHandle(window());
        if (parent)
            flags |= YUTANI_WINDOW_FLAG_PARENT_WID;
    }

    const int totalWidth = m_contentSize.width() + m_left + m_right;
    const int totalHeight = m_contentSize.height() + m_top + m_bottom;
    if (flags & YUTANI_WINDOW_FLAG_PARENT_WID)
        m_window = yutani_window_create_flags(m_integration->server(),
                                              totalWidth, totalHeight, flags, parent);
    else
        m_window = yutani_window_create_flags(m_integration->server(),
                                              totalWidth, totalHeight, flags);
    if (!m_window)
        qFatal("toaru QPA: yutani_window_create_flags() failed");

    m_integration->registerWindow(m_window->wid, this);

    if (m_decorated) {
        struct decor_bounds bounds;
        if (decor_get_bounds(m_window, &bounds) == 0) {
            m_left = bounds.left_width;
            m_top = bounds.top_height;
            m_right = bounds.right_width;
            m_bottom = bounds.bottom_height;
            m_integration->setTopHeight(m_top);
        }
    }
    m_contentSize = QSize(int(m_window->width) - m_left - m_right,
                          int(m_window->height) - m_top - m_bottom);

    // Popups live in the menu stack: above normal windows, below the panel.
    if (m_popup || m_tooltip)
        yutani_set_stack(m_integration->server(), m_window, YUTANI_ZORDER_MENU);

    // Tooltips must not swallow clicks intended for the window below.
    if (m_tooltip)
        yutani_window_update_shape(m_integration->server(), m_window,
                                   YUTANI_SHAPE_THRESHOLD_PASSTHROUGH);

    // A Qt application that never called move()/setGeometry() leaves
    // positionAutomatic set; Yutani has no window manager to place the
    // window, so center it like the native ToaruOS applications do.
    if (m_decorated && !m_popup && !m_tooltip
            && QWindowPrivate::get(window())->positionAutomatic) {
        const int sw = m_integration->screen()->geometry().width();
        const int sh = m_integration->screen()->geometry().height();
        const int fw = m_contentSize.width() + m_left + m_right;
        const int fh = m_contentSize.height() + m_top + m_bottom;
        m_frameX = (sw - fw) / 2;
        m_frameY = (sh - fh) / 2;
        if (m_frameX < 0) m_frameX = 0;
        if (m_frameY < 0) m_frameY = 0;
    } else {
        m_frameX = m_pendingGeometry.x() - m_left;
        m_frameY = m_pendingGeometry.y() - m_top;
    }
    m_pendingGeometry = QRect(m_frameX + m_left, m_frameY + m_top,
                              m_contentSize.width(), m_contentSize.height());

    if (m_frameX != 0 || m_frameY != 0)
        yutani_window_move(m_integration->server(), m_window, m_frameX, m_frameY);

    if (m_visible && !m_advertised) {
        QByteArray name = m_title.toUtf8();
        yutani_window_advertise(m_integration->server(), m_window, name.data());
        m_advertised = true;
    }

    // State the application asked for while the window did not exist yet.
    if (m_visible && (window()->windowState() & Qt::WindowMaximized) && !m_tiled)
        yutani_special_request(m_integration->server(), m_window,
                               YUTANI_SPECIAL_REQUEST_MAXIMIZE);

    renderDecorations();
}

// Yutani has no "hide" request, so closing the client window is the correct
// way to make it disappear.  Qt recreates the platform window on the next
// show().  This matters for reused popups: a QMenu that is hidden used to
// stay on screen with its last contents until the process exited.
void QToaruWindow::hideWindow()
{
    if (!m_window)
        return;

    qlog("hideWindow wid=%u begin", m_window->wid);
    QWindow *restoreFocus = nullptr;
    if (m_popup || m_tooltip) {
        QWindow *parent = window()->transientParent();
        if (parent && parent->handle() && static_cast<QToaruWindow *>(parent->handle())->handle())
            restoreFocus = parent;
    }

    m_integration->unregisterWindow(m_window->wid);
    yutani_close(m_integration->server(), m_window);
    m_window = nullptr;
    m_advertised = false;
    m_active = false;
    m_tiled = false;
    m_minimized = false;
    m_mouseInContent = false;
    qlog("hideWindow closed");

    if (restoreFocus) {
        QToaruWindow *parentWindow = static_cast<QToaruWindow *>(restoreFocus->handle());
        if (parentWindow->handle())
            yutani_focus_window(m_integration->server(), parentWindow->handle()->wid);
        QWindowSystemInterface::handleWindowActivated(restoreFocus);
    }
}

QToaruWindow::~QToaruWindow()
{
    qlog("destroy window wid=%u", m_window ? m_window->wid : 0);
    if (m_window) {
        m_integration->unregisterWindow(m_window->wid);
        yutani_close(m_integration->server(), m_window);
        m_window = nullptr;
    }
}

QRect QToaruWindow::contentRect() const
{
    if (!m_window)
        return m_pendingGeometry;
    return QRect(m_frameX + m_left, m_frameY + m_top,
                 int(m_window->width) - m_left - m_right,
                 int(m_window->height) - m_top - m_bottom);
}

void QToaruWindow::setGeometry(const QRect &rect)
{
    if (rect.width() <= 0 || rect.height() <= 0)
        return;

    m_pendingGeometry = rect;

    if (!m_window) {
        m_contentSize = rect.size();
        return;
    }

    const QSize wanted(rect.width(), rect.height());
    if (wanted != m_contentSize) {
        m_contentSize = wanted;
        yutani_window_resize(m_integration->server(), m_window,
                             uint32_t(wanted.width() + m_left + m_right),
                             uint32_t(wanted.height() + m_top + m_bottom));
    }

    const QPoint framePos(rect.x() - m_left, rect.y() - m_top);
    if (framePos.x() != m_frameX || framePos.y() != m_frameY) {
        m_frameX = framePos.x();
        m_frameY = framePos.y();
        yutani_window_move(m_integration->server(), m_window, framePos.x(), framePos.y());
    }
}

QRect QToaruWindow::geometry() const
{
    return contentRect();
}

void QToaruWindow::setVisible(bool visible)
{
    m_visible = visible;

    if (!visible) {
        hideWindow();
        return;
    }

    ensureWindow();
    if (!m_window)
        return;

    if (!m_advertised) {
        QByteArray name = m_title.toUtf8();
        yutani_window_advertise(m_integration->server(), m_window, name.data());
        if (!m_tooltip && !m_splash)
            yutani_focus_window(m_integration->server(), m_window->wid);
        m_advertised = true;
    }
    renderDecorations();
    QWindowSystemInterface::handleExposeEvent(window(), QRegion(0, 0,
            m_contentSize.width(), m_contentSize.height()));
    if (m_decorated && qEnvironmentVariableIsSet("QTOARU_WARP")) {
        int wx = 0, wy = 0;
        QByteArray spec = qgetenv("QTOARU_WARP");
        if (sscanf(spec.constData(), "%d,%d", &wx, &wy) == 2) {
            qlog("warp %d,%d frame=%d,%d size=%dx%d", wx, wy, m_frameX, m_frameY, m_window->width, m_window->height);
            yutani_window_warp_mouse(m_integration->server(), m_window, wx, wy);
        }
    }
}

void QToaruWindow::setWindowState(Qt::WindowState state)
{
    if (!m_window) {
        // The state is remembered by QWindow and applied by ensureWindow().
        return;
    }

    switch (state) {
    case Qt::WindowMinimized:
        if (!m_minimized) {
            m_minimized = true;
            yutani_special_request(m_integration->server(), m_window,
                                   YUTANI_SPECIAL_REQUEST_MINIMIZE);
        }
        break;
    case Qt::WindowMaximized:
    case Qt::WindowFullScreen:
        m_minimized = false;
        if (!m_tiled)
            yutani_special_request(m_integration->server(), m_window,
                                   YUTANI_SPECIAL_REQUEST_MAXIMIZE);
        break;
    case Qt::WindowNoState:
        m_minimized = false;
        if (m_tiled)
            yutani_special_request(m_integration->server(), m_window,
                                   YUTANI_SPECIAL_REQUEST_MAXIMIZE);
        break;
    default:
        break;
    }
}

void QToaruWindow::setWindowTitle(const QString &title)
{
    m_title = title;
    if (m_window && m_advertised) {
        QByteArray name = m_title.toUtf8();
        yutani_window_advertise(m_integration->server(), m_window, name.data());
    }
    if (m_window)
        renderDecorations();
}

void QToaruWindow::raise()
{
    ensureWindow();
    if (!m_window || m_minimized)
        return;

    // YUTANI_ZORDER_TOP is the single panel/taskbar slot; putting a normal
    // window there would displace the desktop panel.  Popups go to the menu
    // stack and ordinary windows to the top of the regular stack.
    if (m_popup || m_tooltip)
        yutani_set_stack(m_integration->server(), m_window, YUTANI_ZORDER_MENU);
    else
        yutani_set_stack(m_integration->server(), m_window, 1);
}

void QToaruWindow::requestActivateWindow()
{
    if (!m_window)
        return;
    yutani_focus_window(m_integration->server(), m_window->wid);
    setActive(true);
}

void QToaruWindow::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    if (m_window)
        m_window->focused = active ? 1 : 0;
    if (active && m_minimized) {
        // Restored from the panel: the compositor does not send a state
        // notification, but the window is on screen again.
        m_minimized = false;
        if (window())
            QWindowSystemInterface::handleWindowStateChanged(window(), Qt::WindowNoState);
    }
    renderDecorations();
    if (active && window())
        QWindowSystemInterface::handleWindowActivated(window());
}

void QToaruWindow::windowEvent(QEvent *event)
{
    switch (event->type()) {
    case QEvent::WindowTitleChange:
        setWindowTitle(window()->title());
        break;
    case QEvent::WindowActivate:
        setActive(true);
        break;
    case QEvent::WindowDeactivate:
        setActive(false);
        break;
    default:
        break;
    }
    QPlatformWindow::windowEvent(event);
}

QPoint QToaruWindow::mapToGlobal(const QPoint &pos) const
{
    return contentRect().topLeft() + pos;
}

QPoint QToaruWindow::mapFromGlobal(const QPoint &pos) const
{
    return pos - contentRect().topLeft();
}

void QToaruWindow::renderDecorations()
{
    if (!m_decorated || !m_window || !m_window->buffer)
        return;

    gfx_context_t gfx;
    memset(&gfx, 0, sizeof(gfx));
    gfx.width = m_window->width;
    gfx.height = m_window->height;
    gfx.depth = 32;
    gfx.stride = m_window->width * 4;
    gfx._true_stride = gfx.stride;
    gfx.size = gfx.stride * gfx.height;
    gfx.buffer = m_window->buffer;
    gfx.backbuffer = m_window->buffer;

    QByteArray title = m_title.toUtf8();
    render_decorations(m_window, &gfx, title.data());

    // The decorator paints the title bar *and* the left/right/bottom border
    // strips.  Flipping only the top strip left the side borders stale after
    // a focus change, so flip each decorated edge separately (the content in
    // between is flipped by QToaruBackingStore::flush()).
    const int32_t w = int32_t(m_window->width);
    const int32_t h = int32_t(m_window->height);
    if (m_top > 0)
        yutani_flip_region(m_integration->server(), m_window, 0, 0, w, m_top);
    if (m_bottom > 0)
        yutani_flip_region(m_integration->server(), m_window, 0, h - m_bottom, w, m_bottom);
    if (m_left > 0)
        yutani_flip_region(m_integration->server(), m_window, 0, m_top,
                           m_left, h - m_top - m_bottom);
    if (m_right > 0)
        yutani_flip_region(m_integration->server(), m_window, w - m_right, m_top,
                           m_right, h - m_top - m_bottom);
}

void QToaruWindow::applyResizeOffer(uint32_t totalWidth, uint32_t totalHeight, uint32_t flags)
{
    if (!m_window || totalWidth == 0 || totalHeight == 0)
        return;

    // The compositor sends one more offer with the final size when the mouse
    // button is released.  If that size equals the current one, accepting it
    // still swaps in a fresh (uninitialized) buffer, but Qt sees no geometry
    // change and does not repaint -- the window then shows garbage.  Copy the
    // old buffer (content and decorations) instead of repainting.
    if (totalWidth == m_window->width && totalHeight == m_window->height) {
        char *old_buffer = m_window->buffer;
        const uint32_t old_width = m_window->width;
        const uint32_t old_height = m_window->height;
        yutani_window_resize_accept(m_integration->server(), m_window,
                                    totalWidth, totalHeight);
        if (old_buffer && m_window->buffer)
            memcpy(m_window->buffer, old_buffer,
                   size_t(old_width) * old_height * 4);
        const bool was_tiled = m_tiled;
        m_tiled = (flags & YUTANI_RESIZE_TILED) != 0;
        if (was_tiled != m_tiled)
            QWindowSystemInterface::handleWindowStateChanged(window(),
                    m_tiled ? Qt::WindowMaximized : Qt::WindowNoState);
        yutani_window_resize_done(m_integration->server(), m_window);
        return;
    }

    // The decor library calls this synchronously: it swaps in the new shared
    // buffer and waits for RESIZE_BUFID.
    yutani_window_resize_accept(m_integration->server(), m_window, totalWidth, totalHeight);

    if (m_decorated) {
        struct decor_bounds bounds;
        if (decor_get_bounds(m_window, &bounds) == 0) {
            m_left = bounds.left_width;
            m_top = bounds.top_height;
            m_right = bounds.right_width;
            m_bottom = bounds.bottom_height;
            m_integration->setTopHeight(m_top);
        }
    }
    m_contentSize = QSize(int(m_window->width) - m_left - m_right,
                          int(m_window->height) - m_top - m_bottom);
    m_tiled = (flags & YUTANI_RESIZE_TILED) != 0;
    m_minimized = false;
    m_pendingGeometry = QRect(m_frameX + m_left, m_frameY + m_top,
                              m_contentSize.width(), m_contentSize.height());

    // Draw the title bar into the new buffer before Qt paints the content, and
    // let Qt repaint synchronously before telling the server the resize is
    // done; that avoids showing a blank window while the user drags an edge.
    renderDecorations();
    QWindowSystemInterface::handleGeometryChange(window(), contentRect());
    QWindowSystemInterface::handleWindowStateChanged(window(),
            m_tiled ? Qt::WindowMaximized : Qt::WindowNoState);
    QWindowSystemInterface::handleExposeEvent(window(), QRegion(0, 0,
            m_contentSize.width(), m_contentSize.height()));
    QWindowSystemInterface::flushWindowSystemEvents();
    yutani_window_resize_done(m_integration->server(), m_window);
    yutani_flip_region(m_integration->server(), m_window, m_left, m_top,
                       int32_t(m_contentSize.width()), int32_t(m_contentSize.height()));
}

void QToaruWindow::handleMouse(const struct yutani_msg_window_mouse_event *me)
{
    qlog("mouse %d,%d old=%d,%d buttons=%x cmd=%d", me->new_x, me->new_y,
         me->old_x, me->old_y, me->buttons, me->command);
    const int x = me->new_x - m_left;
    const int y = me->new_y - m_top;
    const bool inContent = (x >= 0 && x < m_contentSize.width()
                            && y >= 0 && y < m_contentSize.height());

    // Yutani only reports ENTER/LEAVE at the window boundary, so track the
    // transition between the content area and the client-side decoration.
    // Hover states and cursor changes in Qt depend on these events.
    if (inContent != m_mouseInContent) {
        m_mouseInContent = inContent;
        if (inContent) {
            const QPointF local(x, y);
            const QPointF global = contentRect().topLeft() + local;
            QWindowSystemInterface::handleEnterEvent(window(), local, global);
            // Qt skips setCursor() when the shape did not change, which would
            // lose the cursor after a leave/enter cycle; re-apply it here.
            if (window())
                QWindowPrivate::get(window())->applyCursor();
        } else {
            QWindowSystemInterface::handleLeaveEvent(window());
            if (m_window)
                yutani_window_show_mouse(m_integration->server(), m_window,
                                         YUTANI_CURSOR_TYPE_RESET);
            return;
        }
    }

    if (!inContent)               // title bar, handled by the decorator
        return;

    Qt::MouseButtons buttons;
    if (me->buttons & LEFT_CLICK) buttons |= Qt::LeftButton;
    if (me->buttons & RIGHT_CLICK) buttons |= Qt::RightButton;
    if (me->buttons & MIDDLE_CLICK) buttons |= Qt::MiddleButton;

    const QPointF local(x, y);
    const QPointF global = contentRect().topLeft() + local;
    const Qt::KeyboardModifiers mods = toaruMods(me->modifiers);

    QWindowSystemInterface::handleMouseEvent(window(), local, global, buttons, mods);

    if (me->buttons & MOUSE_SCROLL_UP)
        QWindowSystemInterface::handleWheelEvent(window(), local, global,
                QPoint(), QPoint(0, 120), mods);
    if (me->buttons & MOUSE_SCROLL_DOWN)
        QWindowSystemInterface::handleWheelEvent(window(), local, global,
                QPoint(), QPoint(0, -120), mods);
}

void QToaruWindow::handleKey(const struct yutani_msg_key_event *ke)
{
    const key_event_t *ev = &ke->event;
    const Qt::KeyboardModifiers mods = toaruMods(ev->modifiers);
    const bool ctrl = mods & Qt::ControlModifier;

    int key = toaruToQtKey(ev->keycode, ev->key, ctrl);
    if (key == 0)
        return;

    QString text;
    if (ev->key >= 32 && ev->key < 127 && !ctrl)
        text = QChar(ev->key);

    const QEvent::Type type = (ev->action == KEY_ACTION_DOWN)
            ? QEvent::KeyPress : QEvent::KeyRelease;
    QWindowSystemInterface::handleKeyEvent(window(), type, key, mods, text);
}

// ---------------------------------------------------------------------------
// Cursor

void QToaruWindow::applyCursorShape(Qt::CursorShape shape)
{
    m_cursorShape = shape;
    if (m_window)
        yutani_window_show_mouse(m_integration->server(), m_window,
                                 toaruCursorType(shape));
}

void QToaruWindow::restoreCursor()
{
    applyCursorShape(m_cursorShape);
}

void QToaruCursor::changeCursor(QCursor *cursor, QWindow *window)
{
    if (!m_integration)
        return;

    QToaruWindow *platformWindow = nullptr;
    if (window && window->handle())
        platformWindow = static_cast<QToaruWindow *>(window->handle());

    if (!platformWindow)
        return;

    if (cursor)
        platformWindow->applyCursorShape(cursor->shape());
    else
        platformWindow->restoreCursor();
}

// ---------------------------------------------------------------------------
// QToaruBackingStore

QToaruBackingStore::QToaruBackingStore(QWindow *window, QToaruWindow *platformWindow)
    : QPlatformBackingStore(window), m_platformWindow(platformWindow)
{
    if (m_platformWindow)
        m_platformWindow->setBackingStore(this);
    m_size = platformWindow ? platformWindow->geometry().size() : QSize();
}

void QToaruBackingStore::rebuildImage()
{
    yutani_window_t *win = m_platformWindow ? m_platformWindow->handle() : nullptr;
    if (!win || !win->buffer) {
        m_image = QImage();
        return;
    }
    const int left = m_platformWindow->leftMargin();
    const int top = m_platformWindow->topMargin();
    const int w = int(win->width) - left - m_platformWindow->rightMargin();
    const int h = int(win->height) - top - m_platformWindow->bottomMargin();
    if (w <= 0 || h <= 0) {
        m_image = QImage();
        return;
    }
    m_image = QImage(reinterpret_cast<uchar *>(win->buffer)
                         + size_t(top) * win->width * 4 + size_t(left) * 4,
                     w, h, int(win->width * 4), QImage::Format_ARGB32_Premultiplied);
}

QPaintDevice *QToaruBackingStore::paintDevice()
{
    rebuildImage();
    return &m_image;
}

void QToaruBackingStore::resize(const QSize &size, const QRegion &staticContents)
{
    Q_UNUSED(staticContents);
    m_size = size;
    rebuildImage();
}

void QToaruBackingStore::flush(QWindow *window, const QRegion &region,
                               const QPoint &offset)
{
    Q_UNUSED(window);
    Q_UNUSED(offset);
    yutani_window_t *win = m_platformWindow ? m_platformWindow->handle() : nullptr;
    if (!win || region.isEmpty())
        return;

    const int left = m_platformWindow->leftMargin();
    const int top = m_platformWindow->topMargin();
    const QRect r = region.boundingRect().intersected(
                QRect(0, 0,
                      int(win->width) - left - m_platformWindow->rightMargin(),
                      int(win->height) - top - m_platformWindow->bottomMargin()));
    if (r.isEmpty())
        return;

    yutani_flip_region(m_platformWindow->server(), win,
                       r.x() + left, r.y() + top, r.width(), r.height());
}

QT_END_NAMESPACE
