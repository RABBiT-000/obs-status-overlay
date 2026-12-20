#include "settings.hpp"

#include <obs-module.h>
#include <util/platform.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QTabWidget>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QPushButton>
#include <QRadioButton>
#include <QScreen>
#include <QSpinBox>
#include <QVBoxLayout>

#include <string>

static std::string configFile()
{
	char *dir = obs_module_config_path("");
	if (dir) {
		os_mkdirs(dir);
		bfree(dir);
	}
	char *p = obs_module_config_path("settings.json");
	std::string s = p ? p : "";
	bfree(p);
	return s;
}

OverlayConfig OverlayConfig::load()
{
	OverlayConfig c;
	std::string path = configFile();
	if (path.empty())
		return c;

	obs_data_t *d = obs_data_create_from_json_file_safe(path.c_str(), "bak");
	if (!d)
		return c;

	obs_data_set_default_int(d, "corner", (int)c.corner);
	obs_data_set_default_int(d, "monitor", c.monitor);
	obs_data_set_default_int(d, "margin", c.margin);
	obs_data_set_default_int(d, "dot_size", c.dotSize);
	obs_data_set_default_int(d, "toast_seconds", c.toastSeconds);
	obs_data_set_default_bool(d, "dots_on_desktop", c.dotsOnDesktop);
	obs_data_set_default_bool(d, "hide_from_capture", c.hideFromCapture);
	obs_data_set_default_bool(d, "sounds_enabled", c.soundsEnabled);

	int corner = (int)obs_data_get_int(d, "corner");
	c.corner = (corner >= 0 && corner <= 3) ? (Corner)corner : Corner::TopRight;
	c.monitor = (int)obs_data_get_int(d, "monitor");
	c.margin = (int)obs_data_get_int(d, "margin");
	c.dotSize = (int)obs_data_get_int(d, "dot_size");
	c.toastSeconds = (int)obs_data_get_int(d, "toast_seconds");
	c.dotsOnDesktop = obs_data_get_bool(d, "dots_on_desktop");
	c.hideFromCapture = obs_data_get_bool(d, "hide_from_capture");
	c.soundsEnabled = obs_data_get_bool(d, "sounds_enabled");
	for (int i = 0; i < kSoundEventCount; i++) {
		std::string key = std::string("sound_") + soundEventKey((SoundEvent)i);
		c.sounds[i] = QString::fromUtf8(obs_data_get_string(d, key.c_str()));
	}
	obs_data_release(d);
	return c;
}

void OverlayConfig::save() const
{
	std::string path = configFile();
	if (path.empty())
		return;

	obs_data_t *d = obs_data_create();
	obs_data_set_int(d, "corner", (int)corner);
	obs_data_set_int(d, "monitor", monitor);
	obs_data_set_int(d, "margin", margin);
	obs_data_set_int(d, "dot_size", dotSize);
	obs_data_set_int(d, "toast_seconds", toastSeconds);
	obs_data_set_bool(d, "dots_on_desktop", dotsOnDesktop);
	obs_data_set_bool(d, "hide_from_capture", hideFromCapture);
	obs_data_set_bool(d, "sounds_enabled", soundsEnabled);
	for (int i = 0; i < kSoundEventCount; i++) {
		std::string key = std::string("sound_") + soundEventKey((SoundEvent)i);
		obs_data_set_string(d, key.c_str(), sounds[i].toUtf8().constData());
	}
	obs_data_save_json_safe(d, path.c_str(), "tmp", "bak");
	obs_data_release(d);
}

SettingsDialog::SettingsDialog(const OverlayConfig &cfg, std::function<void(const OverlayConfig &)> onApply,
			       std::function<void()> onTest, QWidget *parent)
	: QDialog(parent), onApply_(std::move(onApply))
{
	setWindowTitle("Status Overlay Settings");

	auto *root = new QVBoxLayout(this);
	auto *tabs = new QTabWidget(this);

	// ---- Overlay tab ----
	auto *page = new QWidget(tabs);
	auto *ov = new QVBoxLayout(page);

	// 2x2 grid that mirrors the four corners of the screen.
	auto *corners = new QGroupBox("Indicator corner", page);
	auto *grid = new QGridLayout(corners);
	const char *names[4] = {"Top left", "Top right", "Bottom left", "Bottom right"};
	for (int i = 0; i < 4; i++) {
		radio_[i] = new QRadioButton(names[i], corners);
		grid->addWidget(radio_[i], i / 2, i % 2);
	}
	radio_[(int)cfg.corner]->setChecked(true);
	ov->addWidget(corners);

	auto *form = new QFormLayout();
	monitor_ = new QComboBox(page);
	monitor_->addItem("Primary display", -1);
	const auto screens = QGuiApplication::screens();
	for (int i = 0; i < screens.size(); i++) {
		QRect g = screens[i]->geometry();
		monitor_->addItem(QString("Display %1 (%2x%3)").arg(i + 1).arg(g.width()).arg(g.height()), i);
	}
	int idx = monitor_->findData(cfg.monitor);
	monitor_->setCurrentIndex(idx >= 0 ? idx : 0);
	form->addRow("Display", monitor_);

	margin_ = new QSpinBox(page);
	margin_->setRange(0, 400);
	margin_->setSuffix(" px");
	margin_->setValue(cfg.margin);
	form->addRow("Margin from edge", margin_);

	dotSize_ = new QSpinBox(page);
	dotSize_->setRange(8, 48);
	dotSize_->setSuffix(" px");
	dotSize_->setValue(cfg.dotSize);
	form->addRow("Dot size", dotSize_);

	seconds_ = new QSpinBox(page);
	seconds_->setRange(1, 30);
	seconds_->setSuffix(" s");
	seconds_->setValue(cfg.toastSeconds);
	form->addRow("Notification duration", seconds_);
	ov->addLayout(form);

	dotsOnDesktop_ = new QCheckBox("Also show status dots on the desktop (not only in full screen)", page);
	dotsOnDesktop_->setChecked(cfg.dotsOnDesktop);
	ov->addWidget(dotsOnDesktop_);

	hideFromCapture_ = new QCheckBox("Hide the overlay from recordings and streams (Windows 10 2004+)", page);
	hideFromCapture_->setChecked(cfg.hideFromCapture);
	ov->addWidget(hideFromCapture_);
	ov->addStretch();
	tabs->addTab(page, "Overlay");

	// ---- Sounds tab ----
	auto *soundPage = new QWidget(tabs);
	auto *sv = new QVBoxLayout(soundPage);
	soundsEnabled_ = new QCheckBox("Play sound effects", soundPage);
	soundsEnabled_->setChecked(cfg.soundsEnabled);
	sv->addWidget(soundsEnabled_);

	auto *sgrid = new QGridLayout();
	for (int i = 0; i < kSoundEventCount; i++) {
		auto *label = new QLabel(soundEventLabel((SoundEvent)i), soundPage);
		auto *edit = new QLineEdit(cfg.sounds[i], soundPage);
		edit->setPlaceholderText("No sound");
		soundEdit_[i] = edit;
		auto *browse = new QPushButton("Browse...", soundPage);
		auto *play = new QPushButton("Play", soundPage);
		auto *clear = new QPushButton("Clear", soundPage);
		sgrid->addWidget(label, i, 0);
		sgrid->addWidget(edit, i, 1);
		sgrid->addWidget(browse, i, 2);
		sgrid->addWidget(play, i, 3);
		sgrid->addWidget(clear, i, 4);

		connect(browse, &QPushButton::clicked, this, [this, edit]() {
			QString f = QFileDialog::getOpenFileName(this, "Choose sound effect", edit->text(),
								 "Audio files (*.wav *.mp3 *.wma);;All files (*)");
			if (!f.isEmpty())
				edit->setText(f);
		});
		connect(play, &QPushButton::clicked, this, [edit]() { playSoundFile(edit->text().trimmed()); });
		connect(clear, &QPushButton::clicked, this, [edit]() { edit->clear(); });
	}
	sgrid->setColumnStretch(1, 1);
	sv->addLayout(sgrid);

	auto *note = new QLabel("Supported: .wav, .mp3, .wma (Windows). Leave a field empty for no sound. "
				"Sounds play through your default output device, so OBS desktop audio capture "
				"will record them too - mute or exclude that device if you do not want them in "
				"your recording or stream.",
				soundPage);
	note->setWordWrap(true);
	sv->addWidget(note);
	sv->addStretch();
	tabs->addTab(soundPage, "Sounds");

	root->addWidget(tabs);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel, this);
	auto *test = buttons->addButton("Test", QDialogButtonBox::ActionRole);
	root->addWidget(buttons);

	connect(test, &QPushButton::clicked, this, [this, onTest]() {
		if (onApply_)
			onApply_(collect()); // preview with the values currently shown
		if (onTest)
			onTest();
	});
	connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this]() {
		if (onApply_)
			onApply_(collect());
	});
	connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
		if (onApply_)
			onApply_(collect());
		accept();
	});
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

OverlayConfig SettingsDialog::collect() const
{
	OverlayConfig c;
	for (int i = 0; i < 4; i++)
		if (radio_[i]->isChecked())
			c.corner = (Corner)i;
	c.monitor = monitor_->currentData().toInt();
	c.margin = margin_->value();
	c.dotSize = dotSize_->value();
	c.toastSeconds = seconds_->value();
	c.dotsOnDesktop = dotsOnDesktop_->isChecked();
	c.hideFromCapture = hideFromCapture_->isChecked();
	c.soundsEnabled = soundsEnabled_->isChecked();
	for (int i = 0; i < kSoundEventCount; i++)
		c.sounds[i] = soundEdit_[i]->text().trimmed();
	return c;
}
