#include <obs-module.h>
#include <obs-frontend-api.h>

#include <QAction>
#include <QMetaObject>
#include <QPointer>
#include <QString>
#include <QWidget>

#include <atomic>
#include <string>

#include "overlay.hpp"
#include "settings.hpp"
#include "sound.hpp"

OBS_DECLARE_MODULE()

MODULE_EXPORT const char *obs_module_description(void)
{
	return "Small on-screen overlay for recording, streaming, replay buffer and audio mute status";
}

MODULE_EXPORT const char *obs_module_name(void)
{
	return "Status Overlay";
}

static QPointer<OverlayWindow> g_overlay;
static QPointer<SettingsDialog> g_dialog;
static OverlayConfig g_cfg;
static std::atomic<bool> g_ready{false}; // false while a scene collection is loading

// Run `fn` on the overlay's (UI) thread. Safe to call from any thread.
template<typename F> static void post(F fn)
{
	OverlayWindow *ov = g_overlay.data();
	if (!ov)
		return;
	QMetaObject::invokeMethod(ov, fn, Qt::QueuedConnection);
}

// Must run on the UI thread (g_cfg is only touched there).
static void playEventSound(SoundEvent e)
{
	if (g_cfg.soundsEnabled)
		playSoundFile(g_cfg.sounds[(int)e]);
}

static void postEvent(OverlayKind kind, const char *text, bool positive, SoundEvent sound)
{
	QString s = QString::fromUtf8(text);
	post([kind, s, positive, sound]() {
		if (g_overlay)
			g_overlay->notify(kind, s, positive);
		playEventSound(sound);
	});
}

static void postActive(OverlayKind kind, bool active)
{
	post([kind, active]() {
		if (g_overlay)
			g_overlay->setActive(kind, active);
	});
}

/* ---------- audio mute tracking ---------- */

static std::string labelFor(obs_source_t *src)
{
	const char *id = obs_source_get_id(src);
	std::string sid = id ? id : "";
	if (sid.find("input_capture") != std::string::npos)
		return "Microphone"; // wasapi / coreaudio / pulse / alsa input capture
	if (sid.find("output_capture") != std::string::npos)
		return "Desktop audio";
	const char *name = obs_source_get_name(src);
	return name && *name ? name : "Audio";
}

static void onMute(void *, calldata_t *cd)
{
	if (!g_ready)
		return;
	auto *src = (obs_source_t *)calldata_ptr(cd, "source");
	if (!src)
		return;
	const bool muted = calldata_bool(cd, "muted");
	QString text = QString::fromUtf8(labelFor(src).c_str()) + (muted ? " muted" : " unmuted");
	post([text, muted]() {
		if (g_overlay)
			g_overlay->notify(OverlayKind::Mute, text, !muted); // muted -> ring, unmuted -> filled dot
		playEventSound(muted ? SoundEvent::Muted : SoundEvent::Unmuted);
	});
}

static void attachMute(obs_source_t *src)
{
	if (!src || !(obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO))
		return;
	signal_handler_t *sh = obs_source_get_signal_handler(src);
	signal_handler_disconnect(sh, "mute", onMute, nullptr); // avoid double connect
	signal_handler_connect(sh, "mute", onMute, nullptr);
}

static void detachMute(obs_source_t *src)
{
	if (!src)
		return;
	signal_handler_disconnect(obs_source_get_signal_handler(src), "mute", onMute, nullptr);
}

static void onSourceCreate(void *, calldata_t *cd)
{
	attachMute((obs_source_t *)calldata_ptr(cd, "source"));
}

static bool enumAttach(void *, obs_source_t *src)
{
	attachMute(src);
	return true;
}

static bool enumDetach(void *, obs_source_t *src)
{
	detachMute(src);
	return true;
}

/* ---------- frontend events ---------- */

static void createOverlay()
{
	if (g_overlay)
		return;
	g_overlay = new OverlayWindow(g_cfg);
}

static void onFrontendEvent(enum obs_frontend_event event, void *)
{
	switch (event) {
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		createOverlay();
		obs_enum_sources(enumAttach, nullptr);
		g_ready = true;
		break;

	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGING:
		g_ready = false;
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		obs_enum_sources(enumAttach, nullptr);
		g_ready = true;
		break;

	case OBS_FRONTEND_EVENT_STREAMING_STARTED:
		postActive(OverlayKind::Streaming, true);
		postEvent(OverlayKind::Streaming, "Streaming started", true, SoundEvent::StreamingStarted);
		break;
	case OBS_FRONTEND_EVENT_STREAMING_STOPPED:
		postActive(OverlayKind::Streaming, false);
		postEvent(OverlayKind::Streaming, "Streaming stopped", false, SoundEvent::StreamingStopped);
		break;

	case OBS_FRONTEND_EVENT_RECORDING_STARTED:
		postActive(OverlayKind::Recording, true);
		postEvent(OverlayKind::Recording, "Recording started", true, SoundEvent::RecordingStarted);
		break;
	case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
		postActive(OverlayKind::Recording, false);
		postEvent(OverlayKind::Recording, "Recording stopped", false, SoundEvent::RecordingStopped);
		break;

	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED:
		postActive(OverlayKind::ReplayBuffer, true);
		postEvent(OverlayKind::ReplayBuffer, "Replay buffer started", true, SoundEvent::ReplayStarted);
		break;
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED:
		postActive(OverlayKind::ReplayBuffer, false);
		postEvent(OverlayKind::ReplayBuffer, "Replay buffer stopped", false, SoundEvent::ReplayStopped);
		break;

	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED:
		postEvent(OverlayKind::ReplaySaved, "Replay saved", true, SoundEvent::ReplaySaved);
		break;

	case OBS_FRONTEND_EVENT_EXIT:
		g_ready = false;
		if (g_dialog)
			g_dialog->close();
		if (g_overlay) {
			g_overlay->hide();
			delete g_overlay.data();
		}
		break;

	default:
		break;
	}
}

/* ---------- settings menu ---------- */

static void showSettings()
{
	if (g_dialog) {
		g_dialog->raise();
		g_dialog->activateWindow();
		return;
	}
	auto *parent = static_cast<QWidget *>(obs_frontend_get_main_window());
	auto *dlg = new SettingsDialog(
		g_cfg,
		[](const OverlayConfig &c) {
			g_cfg = c;
			c.save();
			if (g_overlay)
				g_overlay->setConfig(c);
		},
		[]() {
			if (g_overlay)
				g_overlay->runTest();
		},
		parent);
	dlg->setAttribute(Qt::WA_DeleteOnClose);
	g_dialog = dlg;
	dlg->show();
}

/* ---------- module entry points ---------- */

bool obs_module_load(void)
{
	g_cfg = OverlayConfig::load();

	signal_handler_connect(obs_get_signal_handler(), "source_create", onSourceCreate, nullptr);
	obs_frontend_add_event_callback(onFrontendEvent, nullptr);

	auto *action = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction("Status Overlay Settings..."));
	QObject::connect(action, &QAction::triggered, []() { showSettings(); });

	blog(LOG_INFO, "[obs-status-overlay] loaded");
	return true;
}

void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(onFrontendEvent, nullptr);
	signal_handler_disconnect(obs_get_signal_handler(), "source_create", onSourceCreate, nullptr);
	obs_enum_sources(enumDetach, nullptr);
}
