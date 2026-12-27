/*
 * ElementThemeEditorDialog.cpp - Standalone Telegram .tdesktop-theme-style Element Editor
 *
 * Clean-room original C++17 / Qt; pure ASCII for Windows 10 MSVC without /utf-8.
 */

#include "ElementThemeEditorDialog.h"

#include <QApplication>
#include <QClipboard>
#include <QColorDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>

#include <fstream>
#include <sstream>

namespace lmms::gui
{

ElementThemeEditorDialog::ElementThemeEditorDialog(studio::ThemeTweaker* tweaker, QWidget* parent)
	: QDialog(parent)
	, m_tweaker(tweaker)
{
	setWindowTitle("Element Theme Editor (TG Style)");
	resize(720, 480);

	if (m_tweaker)
	{
		// Strictly mutually exclusive: activating PerElement closes Global editor
		m_tweaker->setActiveMode(studio::ActiveThemeMode::PerElement);
		m_tweaker->addChangeListener([this](const studio::ThemeState&) {
			if (m_tweaker && m_tweaker->activeMode() != studio::ActiveThemeMode::PerElement)
			{
				close();
				return;
			}
			applyDialogTheme();
		});
	}

	auto* root = new QVBoxLayout(this);

	auto* topRow = new QHBoxLayout();
	topRow->addWidget(new QLabel("Search element:", this));
	m_searchEdit = new QLineEdit(this);
	m_searchEdit->setPlaceholderText("Filter keys (playlist, pitchcraft, spectralq4, fxchain...)");
	topRow->addWidget(m_searchEdit, 1);
	root->addLayout(topRow);

	auto* splitter = new QSplitter(Qt::Horizontal, this);
	m_tokenList = new QListWidget(this);
	splitter->addWidget(m_tokenList);

	auto* rightPane = new QWidget(this);
	auto* rightLayout = new QVBoxLayout(rightPane);
	m_tokenNameLabel = new QLabel("Select an element token", this);
	m_tokenNameLabel->setStyleSheet("font-weight: bold; font-size: 13px;");
	rightLayout->addWidget(m_tokenNameLabel);

	auto* swatchRow = new QHBoxLayout();
	m_swatchBtn = new QPushButton("Pick Color", this);
	m_swatchBtn->setFixedSize(110, 34);
	m_hexEdit = new QLineEdit(this);
	m_hexEdit->setPlaceholderText("#RRGGBBAA");
	auto* applyBtn = new QPushButton("Apply Hex", this);
	swatchRow->addWidget(m_swatchBtn);
	swatchRow->addWidget(m_hexEdit, 1);
	swatchRow->addWidget(applyBtn);
	rightLayout->addLayout(swatchRow);

	auto* clipRow = new QHBoxLayout();
	auto* copyBtn = new QPushButton("Copy Hex", this);
	auto* pasteBtn = new QPushButton("Paste Hex", this);
	auto* resetElBtn = new QPushButton("Reset Element", this);
	clipRow->addWidget(copyBtn);
	clipRow->addWidget(pasteBtn);
	clipRow->addWidget(resetElBtn);
	rightLayout->addLayout(clipRow);

	auto* note = new QLabel(
		"Per-Element mode applies exact token hex/alpha colors only.\n"
		"FL-style global macro sliders are disabled while this editor is active.",
		this);
	note->setStyleSheet("color: #9CA3AF; font-size: 11px;");
	rightLayout->addWidget(note);
	rightLayout->addStretch(1);

	auto* ioRow = new QHBoxLayout();
	auto* importBtn = new QPushButton("Import .lmmsTheme...", this);
	auto* exportBtn = new QPushButton("Export .lmmsTheme...", this);
	auto* resetAllBtn = new QPushButton("Reset All", this);
	ioRow->addWidget(importBtn);
	ioRow->addWidget(exportBtn);
	ioRow->addStretch(1);
	ioRow->addWidget(resetAllBtn);
	rightLayout->addLayout(ioRow);

	splitter->addWidget(rightPane);
	splitter->setStretchFactor(0, 1);
	splitter->setStretchFactor(1, 1);
	root->addWidget(splitter, 1);

	connect(m_searchEdit, &QLineEdit::textChanged, this, &ElementThemeEditorDialog::refreshTokenList);
	connect(m_tokenList, &QListWidget::currentItemChanged, this,
		[this](QListWidgetItem* cur, QListWidgetItem*) { onTokenSelected(cur); });
	connect(m_swatchBtn, &QPushButton::clicked, this, &ElementThemeEditorDialog::onPickSwatchColor);
	connect(applyBtn, &QPushButton::clicked, this, &ElementThemeEditorDialog::onApplyHex);
	connect(copyBtn, &QPushButton::clicked, this, &ElementThemeEditorDialog::onCopyHex);
	connect(pasteBtn, &QPushButton::clicked, this, &ElementThemeEditorDialog::onPasteHex);
	connect(resetElBtn, &QPushButton::clicked, this, &ElementThemeEditorDialog::onResetElement);
	connect(resetAllBtn, &QPushButton::clicked, this, &ElementThemeEditorDialog::onResetAll);
	connect(importBtn, &QPushButton::clicked, this, &ElementThemeEditorDialog::onImportTheme);
	connect(exportBtn, &QPushButton::clicked, this, &ElementThemeEditorDialog::onExportTheme);

	refreshTokenList();
	applyDialogTheme();
}

std::string ElementThemeEditorDialog::currentToken() const
{
	auto* item = m_tokenList->currentItem();
	return item ? item->data(Qt::UserRole).toString().toStdString() : std::string{};
}

void ElementThemeEditorDialog::updateSwatch(const studio::RgbaColor& c)
{
	const QString hex = QString::fromStdString(c.toHex(false));
	m_swatchBtn->setStyleSheet(QString("background-color: %1; border: 1px solid #4B5563;").arg(hex));
	m_hexEdit->setText(QString::fromStdString(c.toHex(true)));
}

void ElementThemeEditorDialog::refreshTokenList()
{
	m_tokenList->clear();
	if (!m_tweaker) { return; }
	const auto keys = m_tweaker->searchColorTokens(m_searchEdit->text().toStdString());
	for (const auto& k : keys)
	{
		const auto c = m_tweaker->rawColor(k);
		const QString label = QString("%1   %2")
			.arg(QString::fromStdString(k))
			.arg(QString::fromStdString(c.toHex(true)));
		auto* item = new QListWidgetItem(label, m_tokenList);
		item->setData(Qt::UserRole, QString::fromStdString(k));
	}
	if (m_tokenList->count() > 0)
	{
		m_tokenList->setCurrentRow(0);
	}
}

void ElementThemeEditorDialog::onTokenSelected(QListWidgetItem* item)
{
	if (!m_tweaker || !item) { return; }
	const std::string tok = item->data(Qt::UserRole).toString().toStdString();
	m_tokenNameLabel->setText(QString::fromStdString(tok));
	updateSwatch(m_tweaker->rawColor(tok));
}

void ElementThemeEditorDialog::onPickSwatchColor()
{
	const std::string tok = currentToken();
	if (!m_tweaker || tok.empty()) { return; }
	const auto cur = m_tweaker->rawColor(tok);
	const QColor chosen = QColorDialog::getColor(
		QColor(cur.r, cur.g, cur.b, cur.a), this, "Pick Element Color",
		QColorDialog::ShowAlphaChannel);
	if (!chosen.isValid()) { return; }
	const studio::RgbaColor rgba{
		static_cast<std::uint8_t>(chosen.red()),
		static_cast<std::uint8_t>(chosen.green()),
		static_cast<std::uint8_t>(chosen.blue()),
		static_cast<std::uint8_t>(chosen.alpha())
	};
	m_tweaker->setActiveMode(studio::ActiveThemeMode::PerElement);
	m_tweaker->setColorToken(tok, rgba);
	updateSwatch(rgba);
	refreshTokenList();
}

void ElementThemeEditorDialog::onApplyHex()
{
	const std::string tok = currentToken();
	if (!m_tweaker || tok.empty()) { return; }
	studio::RgbaColor parsed;
	if (!studio::RgbaColor::fromHex(m_hexEdit->text().toStdString(), parsed)) { return; }
	m_tweaker->setActiveMode(studio::ActiveThemeMode::PerElement);
	m_tweaker->setColorToken(tok, parsed);
	updateSwatch(parsed);
	refreshTokenList();
}

void ElementThemeEditorDialog::onCopyHex()
{
	if (QClipboard* cb = QApplication::clipboard())
	{
		cb->setText(m_hexEdit->text());
	}
}

void ElementThemeEditorDialog::onPasteHex()
{
	if (QClipboard* cb = QApplication::clipboard())
	{
		m_hexEdit->setText(cb->text().trimmed());
		onApplyHex();
	}
}

void ElementThemeEditorDialog::onResetElement()
{
	const std::string tok = currentToken();
	if (!m_tweaker || tok.empty()) { return; }
	m_tweaker->resetColorToken(tok);
	updateSwatch(m_tweaker->rawColor(tok));
	refreshTokenList();
}

void ElementThemeEditorDialog::onResetAll()
{
	if (!m_tweaker) { return; }
	m_tweaker->resetToDefault();
	m_tweaker->setActiveMode(studio::ActiveThemeMode::PerElement);
	refreshTokenList();
}

void ElementThemeEditorDialog::onImportTheme()
{
	if (!m_tweaker) { return; }
	const QString path = QFileDialog::getOpenFileName(this, "Import Theme", QString(), "LMMS Theme (*.lmmsTheme *.ini)");
	if (path.isEmpty()) { return; }
	std::ifstream ifs(path.toStdString());
	if (!ifs.is_open()) { return; }
	std::ostringstream oss;
	oss << ifs.rdbuf();
	m_tweaker->importIni(oss.str());
	m_tweaker->setActiveMode(studio::ActiveThemeMode::PerElement);
	refreshTokenList();
}

void ElementThemeEditorDialog::onExportTheme()
{
	if (!m_tweaker) { return; }
	const QString path = QFileDialog::getSaveFileName(this, "Export Theme", "custom.lmmsTheme", "LMMS Theme (*.lmmsTheme *.ini)");
	if (path.isEmpty()) { return; }
	std::ofstream ofs(path.toStdString());
	if (ofs.is_open())
	{
		ofs << m_tweaker->exportIni();
	}
}

void ElementThemeEditorDialog::applyDialogTheme()
{
	if (!m_tweaker) { return; }
	setStyleSheet(QString::fromStdString(m_tweaker->buildGlobalQss()));
}

} // namespace lmms::gui
