/*
 * ElementThemeEditorDialog.h - Standalone Telegram .tdesktop-theme-style Element Editor
 *
 * Searchable, grouped list of EVERY individual UI element key across all modules,
 * with direct color swatch + hex/alpha input, copy/paste hex, Reset Element / Reset All,
 * and .lmmsTheme import/export. Mutually exclusive with GlobalThemeEditorDialog (FL-style).
 *
 * Clean-room original C++17 / Qt; pure ASCII for Windows 10 MSVC without /utf-8.
 */

#ifndef LMMS_GUI_ELEMENT_THEME_EDITOR_DIALOG_H
#define LMMS_GUI_ELEMENT_THEME_EDITOR_DIALOG_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "ThemeTweaker.h"

#include <QDialog>
#include <string>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;

namespace lmms::gui
{

class ElementThemeEditorDialog : public QDialog
{
	Q_OBJECT
public:
	explicit ElementThemeEditorDialog(studio::ThemeTweaker* tweaker, QWidget* parent = nullptr);

private slots:
	void refreshTokenList();
	void onTokenSelected(QListWidgetItem* item);
	void onPickSwatchColor();
	void onApplyHex();
	void onCopyHex();
	void onPasteHex();
	void onResetElement();
	void onResetAll();
	void onImportTheme();
	void onExportTheme();

private:
	void applyDialogTheme();
	std::string currentToken() const;
	void updateSwatch(const studio::RgbaColor& c);

	studio::ThemeTweaker* m_tweaker = nullptr;
	QLineEdit* m_searchEdit = nullptr;
	QListWidget* m_tokenList = nullptr;
	QLabel* m_tokenNameLabel = nullptr;
	QPushButton* m_swatchBtn = nullptr;
	QLineEdit* m_hexEdit = nullptr;
};

} // namespace lmms::gui

#endif // LMMS_GUI_ELEMENT_THEME_EDITOR_DIALOG_H
