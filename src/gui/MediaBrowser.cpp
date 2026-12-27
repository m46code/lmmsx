/*
 * MediaBrowser.cpp - Dockable Qt Media Browser widget (FL Browser / Reaper Media Explorer style)
 *
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#include "MediaBrowser.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace lmms::gui
{

class MediaBrowserWidget : public QDockWidget
{
	Q_OBJECT
public:
	explicit MediaBrowserWidget(studio::MediaBrowserCore* core, QWidget* parent = nullptr)
		: QDockWidget(tr("Media Browser"), parent)
		, m_core(core)
	{
		auto* host = new QWidget(this);
		host->setStyleSheet(
			"QWidget { background-color: #12161D; color: #E2E8F0; font-size: 11px; }"
			"QLineEdit, QComboBox, QListWidget { background-color: #181D26; border: 1px solid #2C3442; border-radius: 3px; }"
			"QPushButton { background-color: #1D2430; border: 1px solid #303949; border-radius: 3px; padding: 3px 6px; }");

		auto* root = new QVBoxLayout(host);
		root->setContentsMargins(6, 6, 6, 6);
		root->setSpacing(4);

		m_searchEdit = new QLineEdit();
		m_searchEdit->setPlaceholderText(tr("Search audio, MIDI, presets..."));
		root->addWidget(m_searchEdit);

		auto* filterRow = new QHBoxLayout();
		m_typeCombo = new QComboBox();
		m_typeCombo->addItems({tr("All"), tr("Audio"), tr("MIDI"), tr("Presets")});
		m_favCheck = new QCheckBox(tr("Favorites"));
		filterRow->addWidget(m_typeCombo);
		filterRow->addWidget(m_favCheck);
		root->addLayout(filterRow);

		m_list = new QListWidget();
		m_list->setDragEnabled(true);
		root->addWidget(m_list, 1);

		auto* bottomRow = new QHBoxLayout();
		m_previewBtn = new QPushButton(tr("Preview"));
		m_metaLabel = new QLabel(tr("BPM: -- | Key: --"));
		bottomRow->addWidget(m_previewBtn);
		bottomRow->addWidget(m_metaLabel, 1);
		root->addLayout(bottomRow);

		setWidget(host);

		connect(m_searchEdit, &QLineEdit::textChanged, this, &MediaBrowserWidget::refresh);
		connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MediaBrowserWidget::refresh);
		connect(m_favCheck, &QCheckBox::toggled, this, &MediaBrowserWidget::refresh);
		connect(m_list, &QListWidget::currentRowChanged, this, &MediaBrowserWidget::onSelectionChanged);
		connect(m_previewBtn, &QPushButton::clicked, this, [this]() {
			if (!m_core || m_list->currentRow() < 0) { return; }
			const auto idx = static_cast<std::size_t>(m_list->currentRow());
			if (idx < m_lastResults.size())
			{
				emit previewRequested(QString::fromStdString(m_lastResults[idx].path));
			}
		});

		refresh();
	}

signals:
	void previewRequested(const QString& path);

private slots:
	void refresh()
	{
		m_list->clear();
		m_lastResults.clear();
		if (!m_core) { return; }
		studio::MediaFilter f;
		f.query = m_searchEdit->text().toStdString();
		f.favoritesOnly = m_favCheck->isChecked();
		const int ti = m_typeCombo->currentIndex();
		if (ti > 0)
		{
			f.filterByType = true;
			f.type = static_cast<studio::MediaItemType>(ti);
		}
		m_lastResults = m_core->queryEntries(f);
		for (const auto& e : m_lastResults)
		{
			QString label = QString::fromStdString(e.name);
			if (e.meta.bpm > 0) { label += QString(" [%1 BPM]").arg(e.meta.bpm); }
			if (!e.meta.keySig.empty()) { label += QString(" [%1]").arg(QString::fromStdString(e.meta.keySig)); }
			m_list->addItem(label);
		}
	}

	void onSelectionChanged(int row)
	{
		if (row < 0 || static_cast<std::size_t>(row) >= m_lastResults.size())
		{
			m_metaLabel->setText(tr("BPM: -- | Key: --"));
			return;
		}
		const auto& m = m_lastResults[static_cast<std::size_t>(row)].meta;
		m_metaLabel->setText(QString("BPM: %1 | Key: %2")
			.arg(m.bpm > 0 ? QString::number(m.bpm) : "--")
			.arg(m.keySig.empty() ? "--" : QString::fromStdString(m.keySig)));
	}

private:
	studio::MediaBrowserCore* m_core = nullptr;
	QLineEdit* m_searchEdit = nullptr;
	QComboBox* m_typeCombo = nullptr;
	QCheckBox* m_favCheck = nullptr;
	QListWidget* m_list = nullptr;
	QPushButton* m_previewBtn = nullptr;
	QLabel* m_metaLabel = nullptr;
	std::vector<studio::MediaEntry> m_lastResults;
};

} // namespace lmms::gui
