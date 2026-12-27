/*
 * ThemeTweakerDialog.h - Reaper-style Theme Development Tweaker & Theme Adjuster UI
 *
 * Clean-room original C++17 / Qt; dark matte obsidian/slate default theme.
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#ifndef LMMS_GUI_THEME_TWEAKER_DIALOG_H
#define LMMS_GUI_THEME_TWEAKER_DIALOG_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "ThemeTweaker.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QSlider;
class QSpinBox;

namespace lmms::gui
{

class ThemeTweakerDialog : public QWidget
{
	Q_OBJECT
public:
	explicit ThemeTweakerDialog(studio::ThemeTweaker* tweaker, QWidget* parent = nullptr);

private slots:
	void onPresetChanged(int index);
	void onSearchChanged(const QString& text);
	void onTokenSelected();
	void onPickColor();
	void onApplyHex();
	void onResetToken();
	void onAdjustChanged();
	void onLayoutChanged();
	void onSaveTheme();
	void onLoadTheme();
	void onRevertTheme();
	void onUndo();
	void onRedo();

private:
	void applyDialogTheme();
	void refreshTokenList();
	void syncControlsFromState();

	studio::ThemeTweaker* m_tweaker = nullptr;
	bool m_updating = false;

	QComboBox* m_presetCombo = nullptr;
	QLineEdit* m_searchEdit = nullptr;
	QListWidget* m_tokenList = nullptr;
	QLineEdit* m_hexEdit = nullptr;
	QLabel* m_swatchLabel = nullptr;
	QLabel* m_statusLabel = nullptr;

	// Theme Adjuster controls
	QSlider* m_gammaSlider = nullptr;
	QSlider* m_tintHueSlider = nullptr;
	QSlider* m_tintSatSlider = nullptr;
	QSlider* m_clipOpacitySlider = nullptr;
	QSlider* m_gridOpacitySlider = nullptr;
	QSpinBox* m_tcpWidthSpin = nullptr;
	QSpinBox* m_mcpWidthSpin = nullptr;
	QSpinBox* m_uiScaleSpin = nullptr;

	QCheckBox* m_cbMute = nullptr;
	QCheckBox* m_cbSolo = nullptr;
	QCheckBox* m_cbPan = nullptr;
	QCheckBox* m_cbVol = nullptr;
	QCheckBox* m_cbFx = nullptr;
	QCheckBox* m_cbSend = nullptr;
	QCheckBox* m_cbLock = nullptr;
	QCheckBox* m_cbMcpCompact = nullptr;
};

} // namespace lmms::gui

#endif // LMMS_GUI_THEME_TWEAKER_DIALOG_H
