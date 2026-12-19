#include "settings.hpp"

#include <obs-module.h>
#include <util/platform.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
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

	int corner = (int)obs_data_get_int(d, "corner");
	c.corner = (corner >= 0 && corner <= 3) ? (Corner)corner : Corner::TopRight;
	c.monitor = (int)obs_data_get_int(d, "monitor");
	c.margin = (int)obs_data_get_int(d, "margin");
	c.dotSize = (int)obs_data_get_int(d, "dot_size");
	c.toastSeconds = (int)obs_data_get_int(d, "toast_seconds");
	c.dotsOnDesktop = obs_data_get_bool(d, "dots_on_desktop");
	c.hideFromCapture = obs_data_get_bool(d, "hide_from_capture");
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
	obs_data_save_json_safe(d, path.c_str(), "tmp", "bak");
	obs_data_release(d);
}

SettingsDialog::SettingsDialog(const OverlayConfig &cfg, std::function<void(const OverlayConfig &)> onApply,
			       std::function<void()> onTest, QWidget *parent)
	: QDialog(parent), onApply_(std::move(onApply))
{
	setWindowTitle("Status Overlay Settings");

	auto *root = new QVBoxLayout(this);

	// 2x2 grid that mirrors the four corners of the screen.
	auto *corners = new QGroupBox("Indicator corner", this);
	auto *grid = new QGridLayout(corners);
	const char *names[4] = {"Top left", "Top right", "Bottom left", "Bottom right"};
	for (int i = 0; i < 4; i++) {
		radio_[i] = new QRadioButton(names[i], corners);
		grid->addWidget(radio_[i], i / 2, i % 2);
	}
	radio_[(int)cfg.corner]->setChecked(true);
	root->addWidget(corners);

	auto *form = new QFormLayout();
	monitor_ = new QComboBox(this);
	monitor_->addItem("Primary display", -1);
	const auto screens = QGuiApplication::screens();
	for (int i = 0; i < screens.size(); i++) {
		QRect g = screens[i]->geometry();
		monitor_->addItem(QString("Display %1 (%2x%3)").arg(i + 1).arg(g.width()).arg(g.height()), i);
	}
	int idx = monitor_->findData(cfg.monitor);
	monitor_->setCurrentIndex(idx >= 0 ? idx : 0);
	form->addRow("Display", monitor_);

	margin_ = new QSpinBox(this);
	margin_->setRange(0, 400);
	margin_->setSuffix(" px");
	margin_->setValue(cfg.margin);
	form->addRow("Margin from edge", margin_);

	dotSize_ = new QSpinBox(this);
	dotSize_->setRange(8, 48);
	dotSize_->setSuffix(" px");
	dotSize_->setValue(cfg.dotSize);
	form->addRow("Dot size", dotSize_);

	seconds_ = new QSpinBox(this);
	seconds_->setRange(1, 30);
	seconds_->setSuffix(" s");
	seconds_->setValue(cfg.toastSeconds);
	form->addRow("Notification duration", seconds_);
	root->addLayout(form);

	dotsOnDesktop_ = new QCheckBox("Also show status dots on the desktop (not only in full screen)", this);
	dotsOnDesktop_->setChecked(cfg.dotsOnDesktop);
	root->addWidget(dotsOnDesktop_);

	hideFromCapture_ = new QCheckBox("Hide the overlay from recordings and streams (Windows 10 2004+)", this);
	hideFromCapture_->setChecked(cfg.hideFromCapture);
	root->addWidget(hideFromCapture_);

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
	return c;
}
