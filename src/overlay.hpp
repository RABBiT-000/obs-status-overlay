#pragma once

#include <QColor>
#include <QString>
#include <QWidget>

#include <deque>
#include <vector>

#include "settings.hpp"

class QScreen;

enum class OverlayKind { Streaming = 0, Recording = 1, ReplayBuffer = 2, Mute = 3, ReplaySaved = 4 };

// A click-through, always-on-top, transparent window pinned to one corner of a display.
//  - Desktop:      stacked "pill" notifications (colored dot + text) that fade out after a few seconds.
//  - Full screen:  compact dots only. Persistent dots while streaming (blue) / recording (red) /
//                  replay buffer (green) are active, plus short-lived dots for stop and mute events.
// All methods must be called on the UI thread.
class OverlayWindow : public QWidget {
public:
	explicit OverlayWindow(const OverlayConfig &cfg);

	void setConfig(const OverlayConfig &cfg);
	void setActive(OverlayKind kind, bool active); // persistent state for Streaming/Recording/ReplayBuffer
	void notify(OverlayKind kind, const QString &text, bool positive);
	void runTest();

protected:
	void paintEvent(QPaintEvent *) override;
	void showEvent(QShowEvent *) override;

private:
	struct Toast {
		OverlayKind kind;
		QString text;
		bool positive; // started / unmuted -> filled dot, stopped / muted -> ring
		qint64 expiresMs;
	};
	struct Dot {
		QColor color;
		bool ring;
		bool pulse;
	};
	struct Row {
		bool pill = false;
		QString text;
		Dot single{};
		std::vector<Dot> dots;
		int w = 0;
		int h = 0;
	};

	void refresh();
	void buildRows();
	QScreen *targetScreen() const;
	bool detectFullscreen() const;
	void applyNativeFlags();
	void raiseTopmost();
	QFont overlayFont() const;

	OverlayConfig cfg_;
	bool active_[3] = {false, false, false};
	bool fullscreen_ = false;
	std::deque<Toast> toasts_;
	std::vector<Row> rows_;
};
