#pragma once

#include <QDialog>
#include <QString>
#include <functional>

#include "sound.hpp"

enum class Corner { TopLeft = 0, TopRight = 1, BottomLeft = 2, BottomRight = 3 };

struct OverlayConfig {
	Corner corner = Corner::TopRight;
	int monitor = -1;           // -1 = primary display, otherwise index into QGuiApplication::screens()
	int margin = 24;            // px from the screen edge
	int dotSize = 14;           // px
	int toastSeconds = 3;       // how long an event notification stays visible
	bool dotsOnDesktop = false; // also show the persistent status dots outside full screen
	bool hideFromCapture = true; // exclude the overlay from OBS captures (Windows 10 2004+)
	bool soundsEnabled = true;
	QString sounds[kSoundEventCount]; // custom sound file per event, empty = silent

	static OverlayConfig load();
	void save() const;
};

class QRadioButton;
class QComboBox;
class QSpinBox;
class QCheckBox;
class QLineEdit;

class SettingsDialog : public QDialog {
public:
	SettingsDialog(const OverlayConfig &cfg, std::function<void(const OverlayConfig &)> onApply,
		       std::function<void()> onTest, QWidget *parent = nullptr);

private:
	OverlayConfig collect() const;

	QRadioButton *radio_[4]{};
	QComboBox *monitor_ = nullptr;
	QSpinBox *margin_ = nullptr;
	QSpinBox *dotSize_ = nullptr;
	QSpinBox *seconds_ = nullptr;
	QCheckBox *dotsOnDesktop_ = nullptr;
	QCheckBox *hideFromCapture_ = nullptr;
	QCheckBox *soundsEnabled_ = nullptr;
	QLineEdit *soundEdit_[kSoundEventCount]{};
	std::function<void(const OverlayConfig &)> onApply_;
};
