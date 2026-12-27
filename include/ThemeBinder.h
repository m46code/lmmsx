/*
 * ThemeBinder.h - Live Qt hot-reload binding helper for ThemeTweaker
 *
 * Connects any Qt widget/dialog (PlaylistWidget, ChannelRackWidget,
 * ReaperFxChainDialog, MediaBrowserWidget, SpectralQ4Dialog, PitchCraftDialog,
 * StudioSamplerDialog, MidiSketchDialog, and built-in LMMS plugin dialogs)
 * to ThemeTweaker's change listener so editing any color token, global
 * gamma/tint/contrast, or loading a .lmmsTheme preset updates the entire UI
 * instantly without restarting.
 *
 * Clean-room original C++17 / Qt; pure ASCII for Windows 10 MSVC without /utf-8.
 */

#ifndef LMMS_GUI_THEME_BINDER_H
#define LMMS_GUI_THEME_BINDER_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "ThemeTweaker.h"

#include <QPointer>
#include <QString>
#include <QWidget>

#include <cstddef>
#include <string>

namespace lmms::gui
{

inline void applyThemeToWidget(QWidget* widget,
	const studio::ThemeTweaker& tweaker,
	const std::string& moduleName)
{
	if (!widget) { return; }
	const std::string qss = tweaker.buildGlobalQss() + "\n" + tweaker.moduleStyleSheet(moduleName);
	widget->setStyleSheet(QString::fromStdString(qss));
	widget->update();
}

inline void applyToBuiltinPlugins(QWidget* rootWidget,
	const studio::ThemeTweaker& tweaker)
{
	if (!rootWidget) { return; }
	const std::string qss = tweaker.buildGlobalQss() + "\n" + tweaker.moduleStyleSheet("BuiltinPlugins");
	const QString qtQss = QString::fromStdString(qss);
	rootWidget->setStyleSheet(qtQss);
	rootWidget->update();

	const auto children = rootWidget->findChildren<QWidget*>();
	for (QWidget* child : children)
	{
		if (!child) { continue; }
		const QString cls = child->metaObject() ? QString::fromLatin1(child->metaObject()->className()) : QString();
		if (cls.contains(QStringLiteral("InstrumentPluginView"))
			|| cls.contains(QStringLiteral("EffectControlDialog"))
			|| cls.contains(QStringLiteral("PluginView"))
			|| cls.contains(QStringLiteral("Knob"))
			|| cls.contains(QStringLiteral("Fader"))
			|| cls.contains(QStringLiteral("LcdSpinBox"))
			|| cls.contains(QStringLiteral("LedCheckBox")))
		{
			child->setStyleSheet(qtQss);
			child->update();
		}
	}
}

inline std::size_t bindThemeToWidget(studio::ThemeTweaker& tweaker,
	QWidget* widget,
	const std::string& moduleName)
{
	applyThemeToWidget(widget, tweaker, moduleName);
	QPointer<QWidget> safeWidget(widget);
	studio::ThemeTweaker* tweakerPtr = &tweaker;
	return tweaker.addChangeListener([safeWidget, tweakerPtr, moduleName](const studio::ThemeState& /*state*/) {
		if (!safeWidget || !tweakerPtr) { return; }
		applyThemeToWidget(safeWidget.data(), *tweakerPtr, moduleName);
	});
}

inline std::size_t bindBuiltinPluginsToTheme(studio::ThemeTweaker& tweaker,
	QWidget* rootWidget)
{
	applyToBuiltinPlugins(rootWidget, tweaker);
	QPointer<QWidget> safeRoot(rootWidget);
	studio::ThemeTweaker* tweakerPtr = &tweaker;
	return tweaker.addChangeListener([safeRoot, tweakerPtr](const studio::ThemeState& /*state*/) {
		if (!safeRoot || !tweakerPtr) { return; }
		applyToBuiltinPlugins(safeRoot.data(), *tweakerPtr);
	});
}

} // namespace lmms::gui

#endif // LMMS_GUI_THEME_BINDER_H
