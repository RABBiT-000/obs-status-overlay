#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX // windows.h must not define min/max macros (they break std::max)
#endif
#endif

#include "overlay.hpp"

#include <QDateTime>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QPainter>
#include <QScreen>
#include <QTimer>

#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#ifdef _MSC_VER
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#endif
#endif

static QColor colorFor(OverlayKind k)
{
	switch (k) {
	case OverlayKind::Streaming:
		return QColor(0x2F, 0x80, 0xFF); // blue  - streaming started
	case OverlayKind::Recording:
		return QColor(0xE5, 0x37, 0x2E); // red   - recording started
	case OverlayKind::ReplayBuffer:
	case OverlayKind::ReplaySaved:
		return QColor(0x2E, 0xC2, 0x7E); // green - replay buffer started
	case OverlayKind::Mute:
	default:
		return QColor(0xF5, 0xA6, 0x23); // amber - audio mute / unmute
	}
}

static qint64 nowMs()
{
	return QDateTime::currentMSecsSinceEpoch();
}

OverlayWindow::OverlayWindow(const OverlayConfig &cfg)
	: QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool |
				   Qt::WindowTransparentForInput | Qt::NoDropShadowWindowHint),
	  cfg_(cfg)
{
	setAttribute(Qt::WA_TranslucentBackground);
	setAttribute(Qt::WA_ShowWithoutActivating);
	setAttribute(Qt::WA_TransparentForMouseEvents);
	setFocusPolicy(Qt::NoFocus);

	auto *timer = new QTimer(this);
	QObject::connect(timer, &QTimer::timeout, this, [this]() { refresh(); });
	timer->start(250);
}

void OverlayWindow::setConfig(const OverlayConfig &cfg)
{
	cfg_ = cfg;
	applyNativeFlags();
	refresh();
}

void OverlayWindow::setActive(OverlayKind kind, bool active)
{
	int i = (int)kind;
	if (i < 0 || i > 2)
		return;
	active_[i] = active;
	refresh();
}

void OverlayWindow::notify(OverlayKind kind, const QString &text, bool positive)
{
	toasts_.push_back({kind, text, positive, nowMs() + (qint64)cfg_.toastSeconds * 1000});
	while (toasts_.size() > 5)
		toasts_.pop_front();
	refresh();
}

void OverlayWindow::runTest()
{
	notify(OverlayKind::Streaming, "Streaming started", true);
	notify(OverlayKind::Recording, "Recording started", true);
	notify(OverlayKind::ReplayBuffer, "Replay buffer started", true);
	notify(OverlayKind::ReplaySaved, "Replay saved", true);
	notify(OverlayKind::Mute, "Microphone muted", false);
}

QFont OverlayWindow::overlayFont() const
{
	QFont f = font();
	f.setPointSizeF(10.5);
	f.setWeight(QFont::DemiBold);
	return f;
}

QScreen *OverlayWindow::targetScreen() const
{
	const auto screens = QGuiApplication::screens();
	if (cfg_.monitor >= 0 && cfg_.monitor < screens.size())
		return screens[cfg_.monitor];
	return QGuiApplication::primaryScreen();
}

bool OverlayWindow::detectFullscreen() const
{
#ifdef _WIN32
	QUERY_USER_NOTIFICATION_STATE state;
	if (SUCCEEDED(SHQueryUserNotificationState(&state))) {
		if (state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE)
			return true;
	}

	// Fallback for borderless-windowed games / video players: the foreground window covers its whole monitor.
	HWND fg = GetForegroundWindow();
	if (!fg || fg == (HWND)winId())
		return false;

	wchar_t cls[64] = {};
	GetClassNameW(fg, cls, 64);
	if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd"))
		return false;

	RECT r;
	if (!GetWindowRect(fg, &r))
		return false;
	MONITORINFO mi = {};
	mi.cbSize = sizeof(mi);
	if (!GetMonitorInfoW(MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST), &mi))
		return false;

	return r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top && r.right >= mi.rcMonitor.right &&
	       r.bottom >= mi.rcMonitor.bottom;
#else
	return false; // full screen detection is only implemented on Windows
#endif
}

void OverlayWindow::applyNativeFlags()
{
#ifdef _WIN32
	if (!testAttribute(Qt::WA_WState_Created))
		return;
	HWND h = (HWND)winId();
	LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
	SetWindowLongPtrW(h, GWL_EXSTYLE, ex | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED);
	// Keeps the overlay out of OBS display/window/game captures so it never ends up in the recording.
	SetWindowDisplayAffinity(h, cfg_.hideFromCapture ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
#endif
}

void OverlayWindow::raiseTopmost()
{
#ifdef _WIN32
	SetWindowPos((HWND)winId(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#else
	raise();
#endif
}

void OverlayWindow::showEvent(QShowEvent *e)
{
	QWidget::showEvent(e);
	applyNativeFlags();
}

void OverlayWindow::buildRows()
{
	rows_.clear();

	const int d = cfg_.dotSize;
	const QFontMetrics fm(overlayFont());
	const bool dotMode = fullscreen_;

	auto toastLive = [&](OverlayKind k) {
		for (const auto &t : toasts_)
			if (t.kind == k && t.positive)
				return true;
		return false;
	};

	if (dotMode || cfg_.dotsOnDesktop) {
		Row row;
		for (int k = 0; k < 3; k++) {
			if (!active_[k])
				continue;
			auto kind = (OverlayKind)k;
			// A freshly started output gets a short halo so the change is noticeable.
			row.dots.push_back({colorFor(kind), false, toastLive(kind)});
		}
		if (dotMode) {
			for (const auto &t : toasts_) {
				// "started" is already represented by the persistent dot above
				if (t.positive && t.kind != OverlayKind::Mute && t.kind != OverlayKind::ReplaySaved)
					continue;
				// a saved replay gets a green dot with a halo so it stands out from the "buffer active" dot
				row.dots.push_back({colorFor(t.kind), !t.positive, t.kind == OverlayKind::ReplaySaved});
			}
		}
		if (!row.dots.empty()) {
			const int n = (int)row.dots.size();
			row.w = 16 + n * d + (n - 1) * 6;
			row.h = d + 16;
			rows_.push_back(std::move(row));
		}
	}

	if (!dotMode) {
		for (const auto &t : toasts_) {
			Row row;
			row.pill = true;
			row.text = t.text;
			row.single = {colorFor(t.kind), !t.positive, false}; // filled = started/unmuted, ring = stopped/muted
			row.w = 12 + d + 8 + fm.horizontalAdvance(t.text) + 14;
			row.h = std::max(fm.height() + 12, d + 12);
			rows_.push_back(std::move(row));
		}
	}
}

void OverlayWindow::refresh()
{
	const qint64 now = nowMs();
	while (!toasts_.empty() && toasts_.front().expiresMs <= now)
		toasts_.pop_front();
	// expiry is not strictly ordered if the duration setting changed, so sweep the rest too
	toasts_.erase(std::remove_if(toasts_.begin(), toasts_.end(), [now](const Toast &t) { return t.expiresMs <= now; }),
		      toasts_.end());

	fullscreen_ = detectFullscreen();
	buildRows();

	if (rows_.empty()) {
		if (isVisible())
			hide();
		return;
	}

	const int gap = 6;
	int w = 0, h = 0;
	for (const auto &r : rows_) {
		w = std::max(w, r.w);
		h += r.h;
	}
	h += gap * ((int)rows_.size() - 1);

	QScreen *sc = targetScreen();
	if (!sc)
		return;
	// In full screen use the whole display, otherwise stay clear of the taskbar / dock.
	const QRect g = fullscreen_ ? sc->geometry() : sc->availableGeometry();
	const bool right = cfg_.corner == Corner::TopRight || cfg_.corner == Corner::BottomRight;
	const bool bottom = cfg_.corner == Corner::BottomLeft || cfg_.corner == Corner::BottomRight;
	const int x = right ? g.right() + 1 - cfg_.margin - w : g.left() + cfg_.margin;
	const int y = bottom ? g.bottom() + 1 - cfg_.margin - h : g.top() + cfg_.margin;

	const QRect target(x, y, w, h);
	if (geometry() != target)
		setGeometry(target);
	if (!isVisible())
		show();
	raiseTopmost();
	update();
}

static void drawDot(QPainter &p, QPointF c, int d, const QColor &col, bool ring, bool pulse)
{
	const qreal r = d / 2.0;
	if (pulse) {
		QColor halo = col;
		halo.setAlpha(90);
		p.setPen(QPen(halo, 2));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(c, r + 3, r + 3);
	}
	if (ring) {
		p.setPen(QPen(col, 2));
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(c, r - 1, r - 1);
	} else {
		p.setPen(Qt::NoPen);
		p.setBrush(col);
		p.drawEllipse(c, r, r);
	}
}

void OverlayWindow::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::TextAntialiasing);
	p.setFont(overlayFont());

	const int d = cfg_.dotSize;
	const bool right = cfg_.corner == Corner::TopRight || cfg_.corner == Corner::BottomRight;
	const QColor bg(24, 24, 28, 225);
	int y = 0;

	for (const auto &r : rows_) {
		const int x = right ? width() - r.w : 0;
		const QRectF box(x, y, r.w, r.h);
		p.setPen(Qt::NoPen);
		p.setBrush(bg);
		p.drawRoundedRect(box, r.h / 2.0, r.h / 2.0);

		if (r.pill) {
			drawDot(p, QPointF(x + 12 + d / 2.0, y + r.h / 2.0), d, r.single.color, r.single.ring, false);
			p.setPen(Qt::white);
			p.drawText(QRect(x + 12 + d + 8, y, r.w - (12 + d + 8), r.h), Qt::AlignVCenter | Qt::AlignLeft,
				   r.text);
		} else {
			int cx = x + 8;
			for (const auto &dot : r.dots) {
				drawDot(p, QPointF(cx + d / 2.0, y + r.h / 2.0), d, dot.color, dot.ring, dot.pulse);
				cx += d + 6;
			}
		}
		y += r.h + 6;
	}
}
