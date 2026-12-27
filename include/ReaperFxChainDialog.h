/*
 * ReaperFxChainDialog.h - Reaper-style FX Chain window & Add FX Browser dialog
 *
 * Dark matte obsidian/slate theme matching SpectralQ4, PitchCraft v2, and PlaylistWidget.
 * Clean-room original C++17 / Qt; zero proprietary Reaper code/assets.
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#ifndef LMMS_GUI_REAPER_FX_CHAIN_DIALOG_H
#define LMMS_GUI_REAPER_FX_CHAIN_DIALOG_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "HybridAutomation.h"
#include "ReaperFxChain.h"

#include <QDialog>
#include <cstdint>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSlider;
class QStackedWidget;

namespace lmms::gui
{

class AddFxBrowserDialog : public QDialog
{
	Q_OBJECT
public:
	explicit AddFxBrowserDialog(studio::FxBrowserCatalog* catalog, QWidget* parent = nullptr);

	bool hasSelection() const { return m_hasSelection; }
	const studio::FxBrowserEntry& selectedEntry() const { return m_selectedEntry; }

private slots:
	void refreshList();
	void onCategoryChanged(int row);
	void onSearchChanged(const QString& text);
	void onToggleFavorite();
	void onInsertSelected();
	void onItemDoubleClicked(QListWidgetItem* item);

private:
	void applyTheme();

	studio::FxBrowserCatalog* m_catalog = nullptr;
	studio::FxCategory m_category = studio::FxCategory::All;
	bool m_hasSelection = false;
	studio::FxBrowserEntry m_selectedEntry{};

	QListWidget* m_categoryList = nullptr;
	QLineEdit* m_searchEdit = nullptr;
	QListWidget* m_pluginList = nullptr;
	QPushButton* m_favBtn = nullptr;
	QPushButton* m_addBtn = nullptr;
};

class ReaperFxChainDialog : public QDialog
{
	Q_OBJECT
public:
	ReaperFxChainDialog(std::uint32_t channelId,
		const QString& channelName,
		studio::ReaperFxChain* chain,
		studio::FxBrowserCatalog* catalog,
		studio::HybridAutomationEngine* automation = nullptr,
		QWidget* parent = nullptr);

	std::uint32_t channelId() const { return m_channelId; }

signals:
	void fxChainModified(std::uint32_t channelId);
	void automationCreated(std::uint32_t channelId);

protected:
	void keyPressEvent(QKeyEvent* event) override;

private slots:
	void refreshChainList();
	void onSlotSelectionChanged(int row);
	void onSlotItemChanged(QListWidgetItem* item);
	void onAddFx();
	void onRemoveFx();
	void onDuplicateFx();
	void onMoveUp();
	void onMoveDown();
	void onChainBypassToggled(bool checked);
	void onUiBypassToggled(bool checked);
	void onWetSliderChanged(int value);
	void onDeltaToggled(bool checked);
	void onPinButtonClicked();
	void onPresetClicked();
	void onParamMenuClicked();

private:
	void applyTheme();
	void updateRightPanel();
	std::uint32_t selectedInstanceId() const;

	std::uint32_t m_channelId = 0;
	QString m_channelName;
	studio::ReaperFxChain* m_chain = nullptr;
	studio::FxBrowserCatalog* m_catalog = nullptr;
	studio::HybridAutomationEngine* m_automation = nullptr;
	bool m_updatingUi = false;

	QListWidget* m_slotList = nullptr;
	QCheckBox* m_chainBypassCheck = nullptr;
	QLabel* m_cpuLabel = nullptr;

	QLabel* m_selectedFxTitle = nullptr;
	QPushButton* m_presetBtn = nullptr;
	QPushButton* m_paramBtn = nullptr;
	QPushButton* m_pinBtn = nullptr;
	QSlider* m_wetSlider = nullptr;
	QLabel* m_wetValueLabel = nullptr;
	QPushButton* m_deltaBtn = nullptr;
	QCheckBox* m_uiBypassCheck = nullptr;
	QLabel* m_embeddedPlaceholder = nullptr;
};

} // namespace lmms::gui

#endif // LMMS_GUI_REAPER_FX_CHAIN_DIALOG_H
