/*
 * ChannelRackWidget.cpp - FL-style compact Channel Rack Qt widget implementation
 */

#include "ChannelRackWidget.h"

#include <QComboBox>
#include <QDial>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lmms::gui
{

ChannelRackWidget::ChannelRackWidget(studio::ChannelRack* rack, QWidget* parent)
	: QWidget(parent)
	, m_rack(rack)
{
	setWindowTitle(tr("Channel Rack"));
	applyTheme();

	auto* root = new QVBoxLayout(this);
	root->setContentsMargins(8, 6, 8, 6);
	root->setSpacing(6);

	auto* top = new QHBoxLayout();
	top->setSpacing(5);

	auto* title = new QLabel(tr("CHANNEL RACK"));
	title->setStyleSheet("color: #2AD1C9; font-weight: bold; letter-spacing: 1px;");
	top->addWidget(title);

	m_patternCombo = new QComboBox();
	m_patternCombo->setMinimumWidth(130);
	top->addWidget(m_patternCombo);

	m_newPatBtn = new QPushButton(tr("+"));
	m_newPatBtn->setFixedWidth(26);
	m_clonePatBtn = new QPushButton(tr("Clone"));
	m_splitPatBtn = new QPushButton(tr("Split"));
	top->addWidget(m_newPatBtn);
	top->addWidget(m_clonePatBtn);
	top->addWidget(m_splitPatBtn);

	top->addSpacing(8);
	top->addWidget(new QLabel(tr("Steps:")));
	m_stepResCombo = new QComboBox();
	m_stepResCombo->addItems({tr("16"), tr("32"), tr("64")});
	top->addWidget(m_stepResCombo);

	top->addSpacing(8);
	top->addWidget(new QLabel(tr("Swing:")));
	m_swingSlider = new QSlider(Qt::Horizontal);
	m_swingSlider->setRange(0, 100);
	m_swingSlider->setFixedWidth(90);
	top->addWidget(m_swingSlider);

	top->addSpacing(8);
	top->addWidget(new QLabel(tr("Graph:")));
	m_graphModeCombo = new QComboBox();
	m_graphModeCombo->addItems({tr("Velocity"), tr("Pitch"), tr("Pan")});
	top->addWidget(m_graphModeCombo);

	top->addStretch(1);

	m_routeMixerBtn = new QPushButton(tr("Route (Ctrl+L)"));
	top->addWidget(m_routeMixerBtn);

	root->addLayout(top);

	auto* scroll = new QScrollArea();
	scroll->setWidgetResizable(true);
	auto* container = new QWidget();
	m_rowsLayout = new QVBoxLayout(container);
	m_rowsLayout->setContentsMargins(4, 4, 4, 4);
	m_rowsLayout->setSpacing(4);
	scroll->setWidget(container);
	root->addWidget(scroll, 1);

	connect(m_patternCombo, QOverload<int>::of(&QComboBox::activated), this, &ChannelRackWidget::onPatternSelected);
	connect(m_newPatBtn, &QPushButton::clicked, this, &ChannelRackWidget::onNewPattern);
	connect(m_clonePatBtn, &QPushButton::clicked, this, &ChannelRackWidget::onClonePattern);
	connect(m_splitPatBtn, &QPushButton::clicked, this, &ChannelRackWidget::onSplitPattern);
	connect(m_swingSlider, &QSlider::valueChanged, this, &ChannelRackWidget::onSwingChanged);
	connect(m_stepResCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ChannelRackWidget::onStepResChanged);
	connect(m_graphModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ChannelRackWidget::onGraphModeChanged);
	connect(m_routeMixerBtn, &QPushButton::clicked, this, &ChannelRackWidget::onRouteSelectedToMixer);

	refreshPatternCombo();
	rebuildView();
	resize(960, 380);
}

void ChannelRackWidget::applyTheme()
{
	setStyleSheet(
		"QWidget { background-color: #12161D; color: #E2E8F0; font-size: 11px; }"
		"QFrame#rackRow { background-color: #181D26; border: 1px solid #2A3240; border-radius: 4px; }"
		"QPushButton { background-color: #1D2430; border: 1px solid #303949; border-radius: 3px; padding: 2px 6px; }"
		"QPushButton:hover { border-color: #2AD1C9; }"
		"QPushButton:checked { background-color: #2AD1C9; color: #0E1116; font-weight: bold; }"
		"QComboBox, QSpinBox { background-color: #181D26; border: 1px solid #2E3746; border-radius: 3px; padding: 2px 4px; }");
}

void ChannelRackWidget::refreshPatternCombo()
{
	if (!m_rack || !m_rack->patternManager()) { return; }
	m_patternCombo->clear();
	const auto pats = m_rack->patternManager()->orderedPatterns();
	int activeIdx = 0;
	for (std::size_t i = 0; i < pats.size(); ++i)
	{
		m_patternCombo->addItem(QString::fromStdString(pats[i].name), static_cast<qulonglong>(pats[i].id));
		if (pats[i].id == m_rack->patternManager()->activePatternId())
		{
			activeIdx = static_cast<int>(i);
		}
	}
	m_patternCombo->setCurrentIndex(activeIdx);
}

void ChannelRackWidget::rebuildView()
{
	while (auto* item = m_rowsLayout->takeAt(0))
	{
		if (auto* w = item->widget()) { w->deleteLater(); }
		delete item;
	}
	if (!m_rack || !m_rack->patternManager()) { return; }

	const auto pid = m_rack->patternManager()->activePatternId();
	const auto steps = m_rack->stepResolution();
	const auto gMode = m_rack->graphEditorMode();

	for (const auto& ch : m_rack->channels())
	{
		auto* rowFrame = new QFrame();
		rowFrame->setObjectName("rackRow");
		auto* row = new QHBoxLayout(rowFrame);
		row->setContentsMargins(6, 4, 6, 4);
		row->setSpacing(4);

		auto* muteBtn = new QPushButton(tr("M"));
		muteBtn->setCheckable(true);
		muteBtn->setChecked(ch.muted);
		muteBtn->setFixedWidth(22);
		connect(muteBtn, &QPushButton::toggled, this, [this, id = ch.id](bool checked) {
			m_rack->setChannelMute(id, checked);
		});
		row->addWidget(muteBtn);

		auto* soloBtn = new QPushButton(tr("S"));
		soloBtn->setCheckable(true);
		soloBtn->setChecked(ch.solo);
		soloBtn->setFixedWidth(22);
		connect(soloBtn, &QPushButton::toggled, this, [this, id = ch.id](bool checked) {
			m_rack->setChannelSolo(id, checked);
		});
		row->addWidget(soloBtn);

		auto* panDial = new QDial();
		panDial->setRange(-100, 100);
		panDial->setValue(static_cast<int>(ch.pan * 100.0f));
		panDial->setFixedSize(24, 24);
		connect(panDial, &QDial::valueChanged, this, [this, id = ch.id](int v) {
			m_rack->setChannelPan(id, static_cast<float>(v) / 100.0f);
		});
		row->addWidget(panDial);

		auto* volDial = new QDial();
		volDial->setRange(0, 100);
		volDial->setValue(static_cast<int>(ch.volume * 100.0f));
		volDial->setFixedSize(24, 24);
		connect(volDial, &QDial::valueChanged, this, [this, id = ch.id](int v) {
			m_rack->setChannelVolume(id, static_cast<float>(v) / 100.0f);
		});
		row->addWidget(volDial);

		auto* nameBtn = new QPushButton(QString::fromStdString(ch.name));
		nameBtn->setCheckable(true);
		nameBtn->setChecked(ch.selected);
		nameBtn->setMinimumWidth(110);
		connect(nameBtn, &QPushButton::toggled, this, [this, id = ch.id](bool checked) {
			m_rack->setChannelSelected(id, checked);
			if (checked) { m_selectedGraphChannel = id; }
		});
		row->addWidget(nameBtn);

		auto* mixerSpin = new QSpinBox();
		mixerSpin->setRange(0, 128);
		mixerSpin->setValue(ch.mixerTrack);
		mixerSpin->setPrefix("FX ");
		mixerSpin->setFixedWidth(56);
		connect(mixerSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, id = ch.id](int v) {
			m_rack->setChannelMixerTrack(id, v);
			emit mixerRouteRequested(id, v);
		});
		row->addWidget(mixerSpin);

		auto* prBtn = new QPushButton(tr("PR"));
		prBtn->setFixedWidth(28);
		connect(prBtn, &QPushButton::clicked, this, [this, id = ch.id]() {
			m_rack->togglePianoRollPreview(id);
			emit openPianoRollRequested(id);
		});
		row->addWidget(prBtn);

		// Step buttons grouped by 4 (beats)
		for (std::uint32_t s = 0; s < steps; ++s)
		{
			if (s > 0 && (s % 4) == 0)
			{
				row->addSpacing(4);
			}
			const auto st = m_rack->patternManager()->getStep(pid, ch.id, s);
			auto* stepBtn = new QPushButton();
			stepBtn->setCheckable(true);
			stepBtn->setChecked(st.active);
			stepBtn->setFixedSize(16, 22);
			const bool oddBeat = ((s / 4) % 2) == 1;
			stepBtn->setStyleSheet(oddBeat
				? "QPushButton { background-color: #242B37; } QPushButton:checked { background-color: #F29F4B; }"
				: "QPushButton { background-color: #1B212B; } QPushButton:checked { background-color: #2AD1C9; }");
			connect(stepBtn, &QPushButton::toggled, this, [this, id = ch.id, s](bool /*checked*/) {
				m_rack->toggleStep(id, s);
			});
			row->addWidget(stepBtn);
		}

		// Mini Graph Editor bar per step for the selected channel
		if (m_selectedGraphChannel == ch.id)
		{
			auto* gLabel = new QLabel(gMode == studio::GraphEditorMode::Velocity ? tr("VEL")
				: (gMode == studio::GraphEditorMode::Pitch ? tr("PCH") : tr("PAN")));
			gLabel->setStyleSheet("color: #F29F4B; font-size: 9px;");
			row->addWidget(gLabel);
		}

		row->addStretch(1);
		m_rowsLayout->addWidget(rowFrame);
	}
	m_rowsLayout->addStretch(1);
}

void ChannelRackWidget::onPatternSelected(int index)
{
	if (!m_rack || !m_rack->patternManager() || index < 0) { return; }
	const auto pid = static_cast<std::uint32_t>(m_patternCombo->itemData(index).toULongLong());
	m_rack->patternManager()->setActivePattern(pid);
	rebuildView();
	emit patternChanged(pid);
}

void ChannelRackWidget::onNewPattern()
{
	if (!m_rack || !m_rack->patternManager()) { return; }
	const auto pid = m_rack->patternManager()->createPattern("", m_rack->stepResolution());
	m_rack->patternManager()->setActivePattern(pid);
	refreshPatternCombo();
	rebuildView();
	emit patternChanged(pid);
}

void ChannelRackWidget::onClonePattern()
{
	if (!m_rack || !m_rack->patternManager()) { return; }
	const auto pid = m_rack->patternManager()->clonePattern(m_rack->patternManager()->activePatternId());
	if (pid != 0)
	{
		m_rack->patternManager()->setActivePattern(pid);
		refreshPatternCombo();
		rebuildView();
		emit patternChanged(pid);
	}
}

void ChannelRackWidget::onSplitPattern()
{
	if (!m_rack || !m_rack->patternManager()) { return; }
	m_rack->patternManager()->splitByChannel(m_rack->patternManager()->activePatternId());
	refreshPatternCombo();
	rebuildView();
}

void ChannelRackWidget::onSwingChanged(int value)
{
	if (!m_rack) { return; }
	m_rack->setSwing(static_cast<float>(value) / 100.0f);
}

void ChannelRackWidget::onStepResChanged(int index)
{
	if (!m_rack) { return; }
	const std::uint32_t steps = (index == 0) ? 16 : (index == 1 ? 32 : 64);
	m_rack->setStepResolution(steps);
	rebuildView();
}

void ChannelRackWidget::onGraphModeChanged(int index)
{
	if (!m_rack) { return; }
	m_rack->setGraphEditorMode(static_cast<studio::GraphEditorMode>(index));
	rebuildView();
}

void ChannelRackWidget::onRouteSelectedToMixer()
{
	if (!m_rack) { return; }
	m_rack->routeSelectedToNextFreeMixerTrack(1);
	rebuildView();
}

} // namespace lmms::gui
