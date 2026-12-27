/*
 * ReaperFxChainDialog.cpp - Reaper-style FX Chain window & Add FX Browser dialog
 *
 * Dark matte obsidian/slate theme matching SpectralQ4, PitchCraft v2, and PlaylistWidget.
 * Clean-room original C++17 / Qt; zero proprietary Reaper code/assets.
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#include "ReaperFxChainDialog.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QSplitter>
#include <QVBoxLayout>

#include <fstream>
#include <sstream>

namespace lmms::gui
{

namespace
{
const char* kDarkDialogStyle = R"(
QDialog {
	background-color: #14161A;
	color: #E5E7EB;
}
QListWidget {
	background-color: #1B1F26;
	border: 1px solid #2D3440;
	color: #E5E7EB;
	selection-background-color: #0E7490;
	selection-color: #FFFFFF;
}
QLineEdit {
	background-color: #1B1F26;
	border: 1px solid #2D3440;
	color: #E5E7EB;
	padding: 4px 6px;
}
QPushButton {
	background-color: #252B36;
	border: 1px solid #353E4D;
	color: #E5E7EB;
	padding: 4px 10px;
}
QPushButton:hover {
	background-color: #303846;
}
QPushButton:checked {
	background-color: #D97706;
	border-color: #F59E0B;
	color: #111318;
}
QCheckBox {
	color: #E5E7EB;
	spacing: 6px;
}
QLabel {
	color: #E5E7EB;
}
)";
} // namespace

// ============================================================================
// AddFxBrowserDialog
// ============================================================================

AddFxBrowserDialog::AddFxBrowserDialog(studio::FxBrowserCatalog* catalog, QWidget* parent)
	: QDialog(parent)
	, m_catalog(catalog)
{
	setWindowTitle("Add FX Browser");
	resize(680, 440);
	applyTheme();

	auto* root = new QVBoxLayout(this);

	auto* searchRow = new QHBoxLayout();
	auto* filterLbl = new QLabel("Filter:", this);
	m_searchEdit = new QLineEdit(this);
	m_searchEdit->setPlaceholderText("Search plugin name, format, or vendor...");
	searchRow->addWidget(filterLbl);
	searchRow->addWidget(m_searchEdit, 1);
	root->addLayout(searchRow);

	auto* splitter = new QSplitter(Qt::Horizontal, this);

	m_categoryList = new QListWidget(this);
	m_categoryList->addItems({
		"All", "Built-in", "VST3", "VST2", "LV2", "LADSPA", "Favorites", "Recent"
	});
	m_categoryList->setMaximumWidth(160);
	m_categoryList->setCurrentRow(0);
	splitter->addWidget(m_categoryList);

	m_pluginList = new QListWidget(this);
	splitter->addWidget(m_pluginList);
	splitter->setStretchFactor(1, 1);
	root->addWidget(splitter, 1);

	auto* btnRow = new QHBoxLayout();
	m_favBtn = new QPushButton("Toggle Favorite", this);
	m_addBtn = new QPushButton("Add Selected", this);
	auto* cancelBtn = new QPushButton("Cancel", this);
	btnRow->addWidget(m_favBtn);
	btnRow->addStretch(1);
	btnRow->addWidget(m_addBtn);
	btnRow->addWidget(cancelBtn);
	root->addLayout(btnRow);

	connect(m_categoryList, &QListWidget::currentRowChanged, this, &AddFxBrowserDialog::onCategoryChanged);
	connect(m_searchEdit, &QLineEdit::textChanged, this, &AddFxBrowserDialog::onSearchChanged);
	connect(m_favBtn, &QPushButton::clicked, this, &AddFxBrowserDialog::onToggleFavorite);
	connect(m_addBtn, &QPushButton::clicked, this, &AddFxBrowserDialog::onInsertSelected);
	connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
	connect(m_pluginList, &QListWidget::itemDoubleClicked, this, &AddFxBrowserDialog::onItemDoubleClicked);

	refreshList();
}

void AddFxBrowserDialog::applyTheme()
{
	setStyleSheet(QString::fromLatin1(kDarkDialogStyle));
}

void AddFxBrowserDialog::onCategoryChanged(int row)
{
	if (row < 0) { return; }
	m_category = static_cast<studio::FxCategory>(row);
	refreshList();
}

void AddFxBrowserDialog::onSearchChanged(const QString& /*text*/)
{
	refreshList();
}

void AddFxBrowserDialog::refreshList()
{
	m_pluginList->clear();
	if (!m_catalog) { return; }

	const auto items = m_catalog->filter(m_category, m_searchEdit->text().toStdString());
	for (const auto& e : items)
	{
		const QString star = e.isFavorite ? "* " : "";
		const QString label = QString("%1%2  [%3]  %4")
			.arg(star)
			.arg(QString::fromStdString(e.displayName))
			.arg(QString::fromStdString(e.format))
			.arg(QString::fromStdString(e.vendor));
		auto* item = new QListWidgetItem(label, m_pluginList);
		item->setData(Qt::UserRole, QString::fromStdString(e.pluginId));
	}
	if (m_pluginList->count() > 0)
	{
		m_pluginList->setCurrentRow(0);
	}
}

void AddFxBrowserDialog::onToggleFavorite()
{
	if (!m_catalog || !m_pluginList->currentItem()) { return; }
	const std::string pid = m_pluginList->currentItem()->data(Qt::UserRole).toString().toStdString();
	m_catalog->setFavorite(pid, !m_catalog->isFavorite(pid));
	refreshList();
}

void AddFxBrowserDialog::onInsertSelected()
{
	if (!m_catalog || !m_pluginList->currentItem()) { return; }
	const std::string pid = m_pluginList->currentItem()->data(Qt::UserRole).toString().toStdString();
	for (const auto& e : m_catalog->entries())
	{
		if (e.pluginId == pid)
		{
			m_selectedEntry = e;
			m_hasSelection = true;
			m_catalog->markUsed(pid);
			accept();
			return;
		}
	}
}

void AddFxBrowserDialog::onItemDoubleClicked(QListWidgetItem* /*item*/)
{
	onInsertSelected();
}

// ============================================================================
// ReaperFxChainDialog
// ============================================================================

ReaperFxChainDialog::ReaperFxChainDialog(std::uint32_t channelId,
	const QString& channelName,
	studio::ReaperFxChain* chain,
	studio::FxBrowserCatalog* catalog,
	studio::HybridAutomationEngine* automation,
	QWidget* parent)
	: QDialog(parent)
	, m_channelId(channelId)
	, m_channelName(channelName)
	, m_chain(chain)
	, m_catalog(catalog)
	, m_automation(automation)
{
	setWindowTitle(QString("FX Chain: %1").arg(channelName));
	resize(860, 500);
	applyTheme();

	auto* root = new QHBoxLayout(this);
	auto* splitter = new QSplitter(Qt::Horizontal, this);

	// Left pane: ordered FX slot list
	auto* leftPane = new QWidget(this);
	auto* leftLayout = new QVBoxLayout(leftPane);
	leftLayout->setContentsMargins(0, 0, 0, 0);

	m_slotList = new QListWidget(this);
	m_slotList->setDragDropMode(QAbstractItemView::InternalMove);
	leftLayout->addWidget(m_slotList, 1);

	auto* leftBtnRow1 = new QHBoxLayout();
	auto* addBtn = new QPushButton("Add (A)", this);
	auto* removeBtn = new QPushButton("Remove", this);
	auto* dupBtn = new QPushButton("Duplicate", this);
	leftBtnRow1->addWidget(addBtn);
	leftBtnRow1->addWidget(removeBtn);
	leftBtnRow1->addWidget(dupBtn);
	leftLayout->addLayout(leftBtnRow1);

	auto* leftBtnRow2 = new QHBoxLayout();
	auto* upBtn = new QPushButton("Up", this);
	auto* downBtn = new QPushButton("Down", this);
	m_chainBypassCheck = new QCheckBox("Bypass Chain", this);
	leftBtnRow2->addWidget(upBtn);
	leftBtnRow2->addWidget(downBtn);
	leftBtnRow2->addStretch(1);
	leftBtnRow2->addWidget(m_chainBypassCheck);
	leftLayout->addLayout(leftBtnRow2);

	m_cpuLabel = new QLabel("CPU: 0.0%", this);
	m_cpuLabel->setStyleSheet("color: #38BDF8; font-weight: bold;");
	leftLayout->addWidget(m_cpuLabel);

	leftPane->setMinimumWidth(240);
	splitter->addWidget(leftPane);

	// Right pane: embedded selected FX panel + Reaper-style toolbar
	auto* rightPane = new QWidget(this);
	auto* rightLayout = new QVBoxLayout(rightPane);
	rightLayout->setContentsMargins(6, 0, 0, 0);

	m_selectedFxTitle = new QLabel("No FX selected", this);
	m_selectedFxTitle->setStyleSheet("font-size: 14px; font-weight: bold; color: #F3F4F6;");
	rightLayout->addWidget(m_selectedFxTitle);

	auto* toolbar = new QHBoxLayout();
	m_presetBtn = new QPushButton("Preset", this);
	m_paramBtn = new QPushButton("Param", this);
	m_pinBtn = new QPushButton("2/2 in-out", this);

	auto* wetLbl = new QLabel("Wet:", this);
	m_wetSlider = new QSlider(Qt::Horizontal, this);
	m_wetSlider->setRange(0, 100);
	m_wetSlider->setValue(100);
	m_wetSlider->setFixedWidth(90);
	m_wetValueLabel = new QLabel("100%", this);
	m_wetValueLabel->setFixedWidth(36);

	m_deltaBtn = new QPushButton("Delta", this);
	m_deltaBtn->setCheckable(true);
	m_uiBypassCheck = new QCheckBox("Bypass", this);

	toolbar->addWidget(m_presetBtn);
	toolbar->addWidget(m_paramBtn);
	toolbar->addWidget(m_pinBtn);
	toolbar->addSpacing(8);
	toolbar->addWidget(wetLbl);
	toolbar->addWidget(m_wetSlider);
	toolbar->addWidget(m_wetValueLabel);
	toolbar->addWidget(m_deltaBtn);
	toolbar->addStretch(1);
	toolbar->addWidget(m_uiBypassCheck);
	rightLayout->addLayout(toolbar);

	m_embeddedPlaceholder = new QLabel(
		"Select an FX slot or click Add (A) to insert a plugin.\n"
		"Supports unlimited FX, Wet/Dry mix, Delta Solo, 3/4 sidechain pins, and presets.",
		this);
	m_embeddedPlaceholder->setAlignment(Qt::AlignCenter);
	m_embeddedPlaceholder->setStyleSheet(
		"background-color: #1B1F26; border: 1px solid #2D3440; color: #9CA3AF; padding: 24px;");
	rightLayout->addWidget(m_embeddedPlaceholder, 1);

	splitter->addWidget(rightPane);
	splitter->setStretchFactor(1, 1);
	root->addWidget(splitter);

	connect(addBtn, &QPushButton::clicked, this, &ReaperFxChainDialog::onAddFx);
	connect(removeBtn, &QPushButton::clicked, this, &ReaperFxChainDialog::onRemoveFx);
	connect(dupBtn, &QPushButton::clicked, this, &ReaperFxChainDialog::onDuplicateFx);
	connect(upBtn, &QPushButton::clicked, this, &ReaperFxChainDialog::onMoveUp);
	connect(downBtn, &QPushButton::clicked, this, &ReaperFxChainDialog::onMoveDown);
	connect(m_chainBypassCheck, &QCheckBox::toggled, this, &ReaperFxChainDialog::onChainBypassToggled);
	connect(m_slotList, &QListWidget::currentRowChanged, this, &ReaperFxChainDialog::onSlotSelectionChanged);
	connect(m_slotList, &QListWidget::itemChanged, this, &ReaperFxChainDialog::onSlotItemChanged);
	connect(m_uiBypassCheck, &QCheckBox::toggled, this, &ReaperFxChainDialog::onUiBypassToggled);
	connect(m_wetSlider, &QSlider::valueChanged, this, &ReaperFxChainDialog::onWetSliderChanged);
	connect(m_deltaBtn, &QPushButton::toggled, this, &ReaperFxChainDialog::onDeltaToggled);
	connect(m_pinBtn, &QPushButton::clicked, this, &ReaperFxChainDialog::onPinButtonClicked);
	connect(m_presetBtn, &QPushButton::clicked, this, &ReaperFxChainDialog::onPresetClicked);
	connect(m_paramBtn, &QPushButton::clicked, this, &ReaperFxChainDialog::onParamMenuClicked);

	refreshChainList();
}

void ReaperFxChainDialog::applyTheme()
{
	setStyleSheet(QString::fromLatin1(kDarkDialogStyle));
}

void ReaperFxChainDialog::keyPressEvent(QKeyEvent* event)
{
	if (event->key() == Qt::Key_A && event->modifiers() == Qt::NoModifier)
	{
		onAddFx();
		return;
	}
	QDialog::keyPressEvent(event);
}

std::uint32_t ReaperFxChainDialog::selectedInstanceId() const
{
	auto* item = m_slotList->currentItem();
	if (!item) { return 0; }
	return static_cast<std::uint32_t>(item->data(Qt::UserRole).toUInt());
}

void ReaperFxChainDialog::refreshChainList()
{
	const std::uint32_t prevSelected = selectedInstanceId();
	m_updatingUi = true;
	m_slotList->clear();

	if (m_chain)
	{
		m_chainBypassCheck->setChecked(m_chain->isChainBypassed(m_channelId));
		const auto& slots = m_chain->slotsForChannel(m_channelId);
		int selectRow = -1;
		for (std::size_t i = 0; i < slots.size(); ++i)
		{
			const auto& s = slots[i];
			const QString title = QString("%1  [%2]")
				.arg(QString::fromStdString(s.displayName))
				.arg(QString::fromStdString(s.format));
			auto* item = new QListWidgetItem(title, m_slotList);
			item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsDragEnabled);
			item->setCheckState(s.bypassed ? Qt::Unchecked : Qt::Checked);
			item->setData(Qt::UserRole, static_cast<unsigned int>(s.instanceId));
			if (s.instanceId == prevSelected)
			{
				selectRow = static_cast<int>(i);
			}
		}
		if (selectRow >= 0) { m_slotList->setCurrentRow(selectRow); }
		else if (m_slotList->count() > 0) { m_slotList->setCurrentRow(0); }

		m_cpuLabel->setText(QString("CPU: %1%").arg(m_chain->totalCpuEstimate(m_channelId), 0, 'f', 1));
	}

	m_updatingUi = false;
	updateRightPanel();
}

void ReaperFxChainDialog::updateRightPanel()
{
	m_updatingUi = true;
	const std::uint32_t id = selectedInstanceId();
	const studio::FxSlot* s = (m_chain && id != 0) ? m_chain->findFx(m_channelId, id) : nullptr;
	if (!s)
	{
		m_selectedFxTitle->setText("No FX selected");
		m_pinBtn->setText("2/2 in-out");
		m_wetSlider->setEnabled(false);
		m_deltaBtn->setEnabled(false);
		m_uiBypassCheck->setEnabled(false);
		m_pinBtn->setEnabled(false);
		m_paramBtn->setEnabled(false);
		m_updatingUi = false;
		return;
	}

	m_selectedFxTitle->setText(QString("%1  (%2)")
		.arg(QString::fromStdString(s->displayName))
		.arg(QString::fromStdString(s->format)));
	m_pinBtn->setText(QString::fromStdString(s->pinRouting.badgeText()));
	m_wetSlider->setEnabled(true);
	m_wetSlider->setValue(static_cast<int>(s->wetPercent + 0.5f));
	m_wetValueLabel->setText(QString("%1%").arg(static_cast<int>(s->wetPercent + 0.5f)));
	m_deltaBtn->setEnabled(true);
	m_deltaBtn->setChecked(s->deltaSolo);
	m_uiBypassCheck->setEnabled(true);
	m_uiBypassCheck->setChecked(s->bypassed);
	m_pinBtn->setEnabled(true);
	m_paramBtn->setEnabled(true);

	m_embeddedPlaceholder->setText(
		QString("Embedded UI Panel: %1\nRouting: %2 | Wet: %3% | Delta: %4\nFormat: %5")
			.arg(QString::fromStdString(s->displayName))
			.arg(QString::fromStdString(s->pinRouting.badgeText()))
			.arg(static_cast<int>(s->wetPercent + 0.5f))
			.arg(s->deltaSolo ? "ON" : "OFF")
			.arg(QString::fromStdString(s->format)));

	m_updatingUi = false;
}

void ReaperFxChainDialog::onSlotSelectionChanged(int /*row*/)
{
	if (!m_updatingUi) { updateRightPanel(); }
}

void ReaperFxChainDialog::onSlotItemChanged(QListWidgetItem* item)
{
	if (m_updatingUi || !m_chain || !item) { return; }
	const std::uint32_t id = static_cast<std::uint32_t>(item->data(Qt::UserRole).toUInt());
	const bool bypassed = (item->checkState() != Qt::Checked);
	m_chain->setFxBypassed(m_channelId, id, bypassed);
	m_cpuLabel->setText(QString("CPU: %1%").arg(m_chain->totalCpuEstimate(m_channelId), 0, 'f', 1));
	updateRightPanel();
	emit fxChainModified(m_channelId);
}

void ReaperFxChainDialog::onAddFx()
{
	if (!m_chain || !m_catalog) { return; }
	AddFxBrowserDialog browser(m_catalog, this);
	if (browser.exec() == QDialog::Accepted && browser.hasSelection())
	{
		const auto& e = browser.selectedEntry();
		m_chain->addFx(m_channelId, e.pluginId, e.displayName, e.format, e.vendor);
		refreshChainList();
		m_slotList->setCurrentRow(m_slotList->count() - 1);
		emit fxChainModified(m_channelId);
	}
}

void ReaperFxChainDialog::onRemoveFx()
{
	const std::uint32_t id = selectedInstanceId();
	if (!m_chain || id == 0) { return; }
	m_chain->removeFx(m_channelId, id);
	refreshChainList();
	emit fxChainModified(m_channelId);
}

void ReaperFxChainDialog::onDuplicateFx()
{
	const std::uint32_t id = selectedInstanceId();
	if (!m_chain || id == 0) { return; }
	m_chain->duplicateFx(m_channelId, id);
	refreshChainList();
	emit fxChainModified(m_channelId);
}

void ReaperFxChainDialog::onMoveUp()
{
	const std::uint32_t id = selectedInstanceId();
	if (!m_chain || id == 0) { return; }
	if (m_chain->moveFxUp(m_channelId, id))
	{
		refreshChainList();
		emit fxChainModified(m_channelId);
	}
}

void ReaperFxChainDialog::onMoveDown()
{
	const std::uint32_t id = selectedInstanceId();
	if (!m_chain || id == 0) { return; }
	if (m_chain->moveFxDown(m_channelId, id))
	{
		refreshChainList();
		emit fxChainModified(m_channelId);
	}
}

void ReaperFxChainDialog::onChainBypassToggled(bool checked)
{
	if (m_updatingUi || !m_chain) { return; }
	m_chain->setChainBypassed(m_channelId, checked);
	m_cpuLabel->setText(QString("CPU: %1%").arg(m_chain->totalCpuEstimate(m_channelId), 0, 'f', 1));
	emit fxChainModified(m_channelId);
}

void ReaperFxChainDialog::onUiBypassToggled(bool checked)
{
	if (m_updatingUi || !m_chain) { return; }
	const std::uint32_t id = selectedInstanceId();
	if (id == 0) { return; }
	m_chain->setFxBypassed(m_channelId, id, checked);
	refreshChainList();
	emit fxChainModified(m_channelId);
}

void ReaperFxChainDialog::onWetSliderChanged(int value)
{
	if (m_updatingUi || !m_chain) { return; }
	const std::uint32_t id = selectedInstanceId();
	if (id == 0) { return; }
	m_chain->setFxWetPercent(m_channelId, id, static_cast<float>(value));
	m_wetValueLabel->setText(QString("%1%").arg(value));
	emit fxChainModified(m_channelId);
}

void ReaperFxChainDialog::onDeltaToggled(bool checked)
{
	if (m_updatingUi || !m_chain) { return; }
	const std::uint32_t id = selectedInstanceId();
	if (id == 0) { return; }
	m_chain->setFxDeltaSolo(m_channelId, id, checked);
	updateRightPanel();
	emit fxChainModified(m_channelId);
}

void ReaperFxChainDialog::onPinButtonClicked()
{
	const std::uint32_t id = selectedInstanceId();
	if (!m_chain || id == 0) { return; }
	auto* s = m_chain->findFx(m_channelId, id);
	if (!s) { return; }

	QMenu menu(this);
	QAction* aStereo = menu.addAction("Stereo (1/2 in-out)");
	QAction* aSidechain = menu.addAction("Sidechain (3/4 in, 1/2 out)");
	QAction* chosen = menu.exec(QCursor::pos());
	if (!chosen) { return; }

	studio::FxPinRouting pins;
	if (chosen == aStereo) { pins.configureStereo12(); }
	else if (chosen == aSidechain) { pins.configureSidechain34(); }
	m_chain->setFxPinRouting(m_channelId, id, pins);
	updateRightPanel();
	emit fxChainModified(m_channelId);
}

void ReaperFxChainDialog::onPresetClicked()
{
	if (!m_chain) { return; }
	QMenu menu(this);
	QAction* aSave = menu.addAction("Save FX Chain Preset...");
	QAction* aLoad = menu.addAction("Load FX Chain Preset...");
	QAction* chosen = menu.exec(QCursor::pos());
	if (!chosen) { return; }

	if (chosen == aSave)
	{
		bool ok = false;
		const QString presetName = QInputDialog::getText(this, "Save FX Chain Preset",
			"Preset name:", QLineEdit::Normal, m_channelName + " Chain", &ok);
		if (!ok || presetName.isEmpty()) { return; }
		const QString path = QFileDialog::getSaveFileName(this, "Save FX Chain Preset",
			presetName + ".lmmsFxChain", "FX Chain Preset (*.lmmsFxChain *.ini)");
		if (path.isEmpty()) { return; }
		std::ofstream ofs(path.toStdString());
		if (ofs.is_open())
		{
			ofs << m_chain->saveChainPreset(m_channelId, presetName.toStdString());
		}
	}
	else if (chosen == aLoad)
	{
		const QString path = QFileDialog::getOpenFileName(this, "Load FX Chain Preset",
			QString(), "FX Chain Preset (*.lmmsFxChain *.ini)");
		if (path.isEmpty()) { return; }
		std::ifstream ifs(path.toStdString());
		if (!ifs.is_open()) { return; }
		std::ostringstream oss;
		oss << ifs.rdbuf();
		m_chain->loadChainPreset(m_channelId, oss.str());
		refreshChainList();
		emit fxChainModified(m_channelId);
	}
}

void ReaperFxChainDialog::onParamMenuClicked()
{
	if (!m_chain || !m_automation) { return; }
	QMenu menu(this);
	QAction* aLane = menu.addAction("Create Inline Automation Lane (Last Touched)");
	QAction* aClip = menu.addAction("Create Automation Clip (Last Touched)");
	const bool enabled = m_chain->lastTouched().valid;
	aLane->setEnabled(enabled);
	aClip->setEnabled(enabled);

	QAction* chosen = menu.exec(QCursor::pos());
	if (!chosen) { return; }
	if (chosen == aLane)
	{
		m_chain->createInlineLaneForLastTouched(*m_automation);
		emit automationCreated(m_channelId);
	}
	else if (chosen == aClip)
	{
		m_chain->createAutomationClipForLastTouched(*m_automation);
		emit automationCreated(m_channelId);
	}
}

} // namespace lmms::gui
