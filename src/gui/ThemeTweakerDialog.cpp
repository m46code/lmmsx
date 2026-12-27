/*
 * ThemeTweakerDialog.cpp - Reaper-style Theme Development Tweaker & Theme Adjuster UI
 *
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#include "ThemeTweakerDialog.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>
#include <QTextStream>
#include <QVBoxLayout>

namespace lmms::gui
{

ThemeTweakerDialog::ThemeTweakerDialog(studio::ThemeTweaker* tweaker, QWidget* parent)
	: QWidget(parent)
	, m_tweaker(tweaker)
{
	setWindowTitle("Theme Development Tweaker & Adjuster");
	resize(760, 520);

	auto* root = new QVBoxLayout(this);
	root->setContentsMargins(8, 8, 8, 8);
	root->setSpacing(6);

	// Top action bar
	auto* topBar = new QHBoxLayout();
	topBar->addWidget(new QLabel("Preset:"));
	m_presetCombo = new QComboBox();
	for (const auto& name : studio::ThemeTweaker::builtinPresetNames())
	{
		m_presetCombo->addItem(QString::fromStdString(name));
	}
	connect(m_presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ThemeTweakerDialog::onPresetChanged);
	topBar->addWidget(m_presetCombo);

	auto* undoBtn = new QPushButton("Undo");
	auto* redoBtn = new QPushButton("Redo");
	auto* loadBtn = new QPushButton("Load .lmmsTheme");
	auto* saveBtn = new QPushButton("Save As...");
	auto* revBtn = new QPushButton("Revert");
	connect(undoBtn, &QPushButton::clicked, this, &ThemeTweakerDialog::onUndo);
	connect(redoBtn, &QPushButton::clicked, this, &ThemeTweakerDialog::onRedo);
	connect(loadBtn, &QPushButton::clicked, this, &ThemeTweakerDialog::onLoadTheme);
	connect(saveBtn, &QPushButton::clicked, this, &ThemeTweakerDialog::onSaveTheme);
	connect(revBtn, &QPushButton::clicked, this, &ThemeTweakerDialog::onRevertTheme);
	topBar->addWidget(undoBtn);
	topBar->addWidget(redoBtn);
	topBar->addStretch(1);
	topBar->addWidget(loadBtn);
	topBar->addWidget(saveBtn);
	topBar->addWidget(revBtn);
	root->addLayout(topBar);

	auto* tabs = new QTabWidget(this);

	// === Tab 1: Theme Tweaker (Color Tokens) ===
	auto* tweakTab = new QWidget();
	auto* twLay = new QVBoxLayout(tweakTab);
	m_searchEdit = new QLineEdit();
	m_searchEdit->setPlaceholderText("Search color token (e.g. bg, meter, pitchcraft, spectralq4)...");
	connect(m_searchEdit, &QLineEdit::textChanged, this, &ThemeTweakerDialog::onSearchChanged);
	twLay->addWidget(m_searchEdit);

	auto* midRow = new QHBoxLayout();
	m_tokenList = new QListWidget();
	connect(m_tokenList, &QListWidget::itemSelectionChanged, this, &ThemeTweakerDialog::onTokenSelected);
	midRow->addWidget(m_tokenList, 1);

	auto* edBox = new QFrame();
	auto* edLay = new QVBoxLayout(edBox);
	m_swatchLabel = new QLabel();
	m_swatchLabel->setFixedSize(120, 48);
	edLay->addWidget(m_swatchLabel);

	m_hexEdit = new QLineEdit();
	m_hexEdit->setPlaceholderText("#RRGGBBAA");
	edLay->addWidget(m_hexEdit);

	auto* applyHexBtn = new QPushButton("Apply Hex");
	auto* pickBtn = new QPushButton("Color Picker...");
	auto* resetTokBtn = new QPushButton("Reset Token");
	connect(applyHexBtn, &QPushButton::clicked, this, &ThemeTweakerDialog::onApplyHex);
	connect(pickBtn, &QPushButton::clicked, this, &ThemeTweakerDialog::onPickColor);
	connect(resetTokBtn, &QPushButton::clicked, this, &ThemeTweakerDialog::onResetToken);
	edLay->addWidget(applyHexBtn);
	edLay->addWidget(pickBtn);
	edLay->addWidget(resetTokBtn);
	edLay->addStretch(1);
	midRow->addWidget(edBox);
	twLay->addLayout(midRow, 1);

	tabs->addTab(tweakTab, "Theme Tweaker");

	// === Tab 2: Theme Adjuster (Global + TCP/MCP Layout Rules) ===
	auto* adjTab = new QWidget();
	auto* form = new QFormLayout(adjTab);

	m_gammaSlider = new QSlider(Qt::Horizontal);
	m_gammaSlider->setRange(50, 200);
	m_gammaSlider->setValue(100);
	m_tintHueSlider = new QSlider(Qt::Horizontal);
	m_tintHueSlider->setRange(0, 359);
	m_tintSatSlider = new QSlider(Qt::Horizontal);
	m_tintSatSlider->setRange(0, 100);
	m_clipOpacitySlider = new QSlider(Qt::Horizontal);
	m_clipOpacitySlider->setRange(20, 100);
	m_clipOpacitySlider->setValue(72);
	m_gridOpacitySlider = new QSlider(Qt::Horizontal);
	m_gridOpacitySlider->setRange(10, 100);
	m_gridOpacitySlider->setValue(55);

	for (auto* sl : {m_gammaSlider, m_tintHueSlider, m_tintSatSlider})
	{
		connect(sl, &QSlider::valueChanged, this, &ThemeTweakerDialog::onAdjustChanged);
	}
	for (auto* sl : {m_clipOpacitySlider, m_gridOpacitySlider})
	{
		connect(sl, &QSlider::valueChanged, this, &ThemeTweakerDialog::onLayoutChanged);
	}

	form->addRow("Global Gamma (x100):", m_gammaSlider);
	form->addRow("Tint Hue (deg):", m_tintHueSlider);
	form->addRow("Tint Saturation (%):", m_tintSatSlider);
	form->addRow("Clip Body Opacity (%):", m_clipOpacitySlider);
	form->addRow("Grid Line Opacity (%):", m_gridOpacitySlider);

	m_tcpWidthSpin = new QSpinBox();
	m_tcpWidthSpin->setRange(96, 360);
	m_mcpWidthSpin = new QSpinBox();
	m_mcpWidthSpin->setRange(48, 160);
	m_uiScaleSpin = new QSpinBox();
	m_uiScaleSpin->setRange(75, 200);
	m_uiScaleSpin->setSuffix(" %");
	for (auto* sb : {m_tcpWidthSpin, m_mcpWidthSpin, m_uiScaleSpin})
	{
		connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, &ThemeTweakerDialog::onLayoutChanged);
	}
	form->addRow("TCP Header Width (px):", m_tcpWidthSpin);
	form->addRow("MCP Strip Width (px):", m_mcpWidthSpin);
	form->addRow("UI Scale:", m_uiScaleSpin);

	auto* visRow = new QHBoxLayout();
	m_cbMute = new QCheckBox("Mute");
	m_cbSolo = new QCheckBox("Solo");
	m_cbPan = new QCheckBox("Pan");
	m_cbVol = new QCheckBox("Vol");
	m_cbFx = new QCheckBox("FX");
	m_cbSend = new QCheckBox("Send");
	m_cbLock = new QCheckBox("Lock");
	m_cbMcpCompact = new QCheckBox("MCP Compact");
	for (auto* cb : {m_cbMute, m_cbSolo, m_cbPan, m_cbVol, m_cbFx, m_cbSend, m_cbLock, m_cbMcpCompact})
	{
		connect(cb, &QCheckBox::toggled, this, &ThemeTweakerDialog::onLayoutChanged);
		visRow->addWidget(cb);
	}
	form->addRow("TCP / MCP Visibility:", visRow);

	tabs->addTab(adjTab, "Theme Adjuster");
	root->addWidget(tabs, 1);

	m_statusLabel = new QLabel("Active theme: Obsidian Studio");
	root->addWidget(m_statusLabel);

	applyDialogTheme();
	syncControlsFromState();
	refreshTokenList();
}

void ThemeTweakerDialog::applyDialogTheme()
{
	setStyleSheet(
		"QWidget { background: #14161A; color: #E5E7EB; font-size: 11px; }"
		"QPushButton { background: #282E38; border: 1px solid #3F4756; border-radius: 3px; padding: 3px 8px; color: #E5E7EB; }"
		"QPushButton:hover { background: #333B48; }"
		"QLineEdit, QListWidget, QComboBox, QSpinBox { background: #15181D; border: 1px solid #3F4756; border-radius: 2px; color: #E5E7EB; }"
	);
}

void ThemeTweakerDialog::refreshTokenList()
{
	if (!m_tweaker) { return; }
	m_tokenList->clear();
	const auto tokens = m_tweaker->searchColorTokens(m_searchEdit->text().toStdString());
	for (const auto& t : tokens)
	{
		const auto c = m_tweaker->rawColor(t);
		auto* item = new QListWidgetItem(QString::fromStdString(t + "   " + c.toHex(true)));
		item->setData(Qt::UserRole, QString::fromStdString(t));
		m_tokenList->addItem(item);
	}
}

void ThemeTweakerDialog::syncControlsFromState()
{
	if (!m_tweaker) { return; }
	m_updating = true;
	const auto& st = m_tweaker->state();
	m_gammaSlider->setValue(static_cast<int>(st.adjust.gamma * 100.0));
	m_tintHueSlider->setValue(static_cast<int>(st.adjust.tintHueDeg));
	m_tintSatSlider->setValue(static_cast<int>(st.adjust.tintSat * 100.0));
	m_clipOpacitySlider->setValue(static_cast<int>(st.layout.clipBodyOpacity * 100.0));
	m_gridOpacitySlider->setValue(static_cast<int>(st.layout.gridLineOpacity * 100.0));
	m_tcpWidthSpin->setValue(st.layout.tcp.headerWidthPx);
	m_mcpWidthSpin->setValue(st.layout.mcp.stripWidthPx);
	m_uiScaleSpin->setValue(st.layout.uiScalePercent);
	m_cbMute->setChecked(st.layout.tcp.showMute);
	m_cbSolo->setChecked(st.layout.tcp.showSolo);
	m_cbPan->setChecked(st.layout.tcp.showPan);
	m_cbVol->setChecked(st.layout.tcp.showVol);
	m_cbFx->setChecked(st.layout.tcp.showFx);
	m_cbSend->setChecked(st.layout.tcp.showSend);
	m_cbLock->setChecked(st.layout.tcp.showLock);
	m_cbMcpCompact->setChecked(st.layout.mcp.compactMode);
	m_statusLabel->setText(QString("Active theme: %1").arg(QString::fromStdString(st.name)));
	m_updating = false;
}

void ThemeTweakerDialog::onPresetChanged(int /*index*/)
{
	if (!m_tweaker || m_updating) { return; }
	m_tweaker->applyPreset(m_presetCombo->currentText().toStdString());
	syncControlsFromState();
	refreshTokenList();
}

void ThemeTweakerDialog::onSearchChanged(const QString& /*text*/)
{
	refreshTokenList();
}

void ThemeTweakerDialog::onTokenSelected()
{
	if (!m_tweaker) { return; }
	auto* item = m_tokenList->currentItem();
	if (!item) { return; }
	const std::string tok = item->data(Qt::UserRole).toString().toStdString();
	const auto c = m_tweaker->rawColor(tok);
	m_hexEdit->setText(QString::fromStdString(c.toHex(true)));
	m_swatchLabel->setStyleSheet(QString("background: %1; border: 1px solid #4B5563;").arg(QString::fromStdString(c.toHex(false))));
}

void ThemeTweakerDialog::onPickColor()
{
	if (!m_tweaker) { return; }
	auto* item = m_tokenList->currentItem();
	if (!item) { return; }
	const std::string tok = item->data(Qt::UserRole).toString().toStdString();
	const auto cur = m_tweaker->rawColor(tok);
	const QColor picked = QColorDialog::getColor(QColor(cur.r, cur.g, cur.b, cur.a), this, "Pick Token Color", QColorDialog::ShowAlphaChannel);
	if (picked.isValid())
	{
		studio::RgbaColor nc{
			static_cast<std::uint8_t>(picked.red()),
			static_cast<std::uint8_t>(picked.green()),
			static_cast<std::uint8_t>(picked.blue()),
			static_cast<std::uint8_t>(picked.alpha())
		};
		m_tweaker->setColorToken(tok, nc);
		refreshTokenList();
		m_hexEdit->setText(QString::fromStdString(nc.toHex(true)));
		m_swatchLabel->setStyleSheet(QString("background: %1; border: 1px solid #4B5563;").arg(QString::fromStdString(nc.toHex(false))));
	}
}

void ThemeTweakerDialog::onApplyHex()
{
	if (!m_tweaker) { return; }
	auto* item = m_tokenList->currentItem();
	if (!item) { return; }
	studio::RgbaColor nc;
	if (!studio::RgbaColor::fromHex(m_hexEdit->text().toStdString(), nc)) { return; }
	const std::string tok = item->data(Qt::UserRole).toString().toStdString();
	m_tweaker->setColorToken(tok, nc);
	refreshTokenList();
	m_swatchLabel->setStyleSheet(QString("background: %1; border: 1px solid #4B5563;").arg(QString::fromStdString(nc.toHex(false))));
}

void ThemeTweakerDialog::onResetToken()
{
	if (!m_tweaker) { return; }
	auto* item = m_tokenList->currentItem();
	if (!item) { return; }
	m_tweaker->resetColorToken(item->data(Qt::UserRole).toString().toStdString());
	refreshTokenList();
	onTokenSelected();
}

void ThemeTweakerDialog::onAdjustChanged()
{
	if (!m_tweaker || m_updating) { return; }
	studio::GlobalColorAdjust adj = m_tweaker->globalAdjust();
	adj.gamma = static_cast<double>(m_gammaSlider->value()) / 100.0;
	adj.tintHueDeg = static_cast<double>(m_tintHueSlider->value());
	adj.tintSat = static_cast<double>(m_tintSatSlider->value()) / 100.0;
	m_tweaker->setGlobalAdjust(adj, false);
}

void ThemeTweakerDialog::onLayoutChanged()
{
	if (!m_tweaker || m_updating) { return; }
	studio::ThemeLayoutParams lay = m_tweaker->layout();
	lay.clipBodyOpacity = static_cast<double>(m_clipOpacitySlider->value()) / 100.0;
	lay.gridLineOpacity = static_cast<double>(m_gridOpacitySlider->value()) / 100.0;
	lay.tcp.headerWidthPx = m_tcpWidthSpin->value();
	lay.mcp.stripWidthPx = m_mcpWidthSpin->value();
	lay.uiScalePercent = m_uiScaleSpin->value();
	lay.tcp.showMute = m_cbMute->isChecked();
	lay.tcp.showSolo = m_cbSolo->isChecked();
	lay.tcp.showPan = m_cbPan->isChecked();
	lay.tcp.showVol = m_cbVol->isChecked();
	lay.tcp.showFx = m_cbFx->isChecked();
	lay.tcp.showSend = m_cbSend->isChecked();
	lay.tcp.showLock = m_cbLock->isChecked();
	lay.mcp.compactMode = m_cbMcpCompact->isChecked();
	m_tweaker->setLayout(lay, false);
}

void ThemeTweakerDialog::onSaveTheme()
{
	if (!m_tweaker) { return; }
	const QString path = QFileDialog::getSaveFileName(this, "Save Theme", "ObsidianStudio.lmmsTheme", "LMMS Theme (*.lmmsTheme)");
	if (path.isEmpty()) { return; }
	QFile f(path);
	if (f.open(QIODevice::WriteOnly | QIODevice::Text))
	{
		QTextStream ts(&f);
		ts << QString::fromStdString(m_tweaker->exportIni());
		m_statusLabel->setText("Saved: " + path);
	}
}

void ThemeTweakerDialog::onLoadTheme()
{
	if (!m_tweaker) { return; }
	const QString path = QFileDialog::getOpenFileName(this, "Load Theme", "", "LMMS Theme (*.lmmsTheme);;All Files (*)");
	if (path.isEmpty()) { return; }
	QFile f(path);
	if (f.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		QTextStream ts(&f);
		if (m_tweaker->importIni(ts.readAll().toStdString()))
		{
			syncControlsFromState();
			refreshTokenList();
			m_statusLabel->setText("Loaded: " + path);
		}
	}
}

void ThemeTweakerDialog::onRevertTheme()
{
	if (!m_tweaker) { return; }
	m_tweaker->resetToDefault();
	syncControlsFromState();
	refreshTokenList();
}

void ThemeTweakerDialog::onUndo()
{
	if (m_tweaker && m_tweaker->undo())
	{
		syncControlsFromState();
		refreshTokenList();
	}
}

void ThemeTweakerDialog::onRedo()
{
	if (m_tweaker && m_tweaker->redo())
	{
		syncControlsFromState();
		refreshTokenList();
	}
}

} // namespace lmms::gui
