/*
 * GlobalThemeEditorDialog.h - Standalone FL Studio-style Global Theme Editor
 *
 * Contains ONLY global macro sliders (Hue Shift, Saturation, Brightness / Lightness,
 * Contrast, Text Contrast, Meters / Highlight Tint) and built-in dark theme presets
 * (Obsidian Studio, Reaper Graphite, Midnight Cyan, Carbon Amber).
 * Mutually exclusive with ElementThemeEditorDialog (TG-style).
 *
 * Clean-room original C++17 / Qt; pure ASCII for Windows 10 MSVC without /utf-8.
 */

#ifndef LMMS_GUI_GLOBAL_THEME_EDITOR_DIALOG_H
#define LMMS_GUI_GLOBAL_THEME_EDITOR_DIALOG_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "ThemeTweaker.h"

#include <QDialog>

class QComboBox;
class QSlider;

namespace lmms::gui
{

class GlobalThemeEditorDialog : public QDialog
{
	Q_OBJECT
public:
	explicit GlobalThemeEditorDialog(studio::ThemeTweaker* tweaker, QWidget* parent = nullptr);

private slots:
	void onPresetChanged(const QString& name);
	void onSliderChanged();
	void onResetMacros();

private:
	void syncSlidersFromState();
	void applyDialogTheme();

	studio::ThemeTweaker* m_tweaker = nullptr;
	bool m_updating = false;

	QComboBox* m_presetCombo = nullptr;
	QSlider* m_hueSlider = nullptr;
	QSlider* m_satSlider = nullptr;
	QSlider* m_brightSlider = nullptr;
	QSlider* m_contrastSlider = nullptr;
	QSlider* m_textContrastSlider = nullptr;
	QSlider* m_metersTintSlider = nullptr;
};

} // namespace lmms::gui

#endif // LMMS_GUI_GLOBAL_THEME_EDITOR_DIALOG_H
