////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2026 Kink contributors
//
//  This file is part of Kink, which is based on OVITO (Open Visualization Tool).
//
//  Kink is free software; you can redistribute it and/or modify it either under the
//  terms of the GNU General Public License version 3 as published by the Free Software
//  Foundation (the "GPL") or, at your option, under the terms of the MIT License.
//  If you do not alter this notice, a recipient may use your version of this
//  file under either the GPL or the MIT License.
//
//  You should have received a copy of the GPL along with this program in a
//  file LICENSE.GPL.txt.  You should have received a copy of the MIT License along
//  with this program in a file LICENSE.MIT.txt
//
//  This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY KIND,
//  either express or implied. See the GPL or the MIT License for the specific language
//  governing rights and limitations.
//
////////////////////////////////////////////////////////////////////////////////////////

#include <ovito/stdobj/gui/StdObjGui.h>
#include <ovito/stdobj/properties/PropertyContainer.h>
#include <ovito/stdobj/properties/Property.h>
#include <ovito/stdobj/properties/ElementType.h>
#include <ovito/stdobj/simcell/SimulationCell.h>
#include <ovito/core/dataset/data/DataCollection.h>
#include "MetricsSidePanel.h"

namespace Ovito {

IMPLEMENT_CREATABLE_OVITO_CLASS(MetricsSidePanel);

/// Number of histogram bins.
static constexpr int HistogramBinCount = 40;

/// Properties tried first, in this order, when no histogram property has been chosen yet.
static const char* const PreferredHistogramProperties[] = { "c_pe", "Potential Energy", "PotentialEnergy", "pe", "c_ke", "Charge" };

/// Settings key that remembers the property the user chose for the histogram.
static const char* const HistogramPropertySetting = "app/metrics/histogram_property";

/**
 * Bar chart of a histogram, with the value range under it.
 */
class MetricsHistogramWidget : public QWidget
{
public:
    MetricsHistogramWidget() { setMinimumHeight(110); setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed); }

    void setHistogram(std::vector<size_t> counts, double minValue, double maxValue) {
        _counts = std::move(counts);
        _minValue = minValue;
        _maxValue = maxValue;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const QFontMetrics fm(font());
        const QRect plot = rect().adjusted(1, 1, -1, -fm.height() - 3);
        painter.fillRect(plot, palette().color(QPalette::AlternateBase));
        if(_counts.empty()) {
            painter.setPen(palette().color(QPalette::Disabled, QPalette::WindowText));
            painter.drawText(plot, Qt::AlignCenter, MetricsSidePanel::tr("No data"));
            return;
        }
        const size_t maxCount = std::max<size_t>(1, *std::max_element(_counts.begin(), _counts.end()));
        const double barWidth = double(plot.width()) / _counts.size();
        const QColor barColor = palette().color(QPalette::Highlight);
        for(size_t i = 0; i < _counts.size(); i++) {
            if(_counts[i] == 0) continue;
            // Keep any non-empty bin at least one pixel tall, so rare values remain visible.
            const double barHeight = std::max(1.0, double(plot.height()) * _counts[i] / maxCount);
            painter.fillRect(QRectF(plot.left() + i * barWidth, plot.bottom() + 1 - barHeight, std::max(1.0, barWidth - 1.0), barHeight), barColor);
        }
        painter.setPen(palette().color(QPalette::WindowText));
        const QRect labels(plot.left(), plot.bottom() + 2, plot.width(), fm.height());
        painter.drawText(labels, Qt::AlignLeft | Qt::AlignTop, QString::number(_minValue, 'g', 4));
        painter.drawText(labels, Qt::AlignRight | Qt::AlignTop, QString::number(_maxValue, 'g', 4));
    }

private:
    std::vector<size_t> _counts;
    double _minValue = 0, _maxValue = 0;
};

/******************************************************************************
* Creates the widget shown in the strip.
******************************************************************************/
QWidget* MetricsSidePanel::createWidget()
{
    QWidget* panel = new QWidget();
    panel->setObjectName(QStringLiteral("KinkMetricsPanel"));
    QVBoxLayout* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(8, 6, 8, 6);
    layout->setSpacing(4);

    auto addHeading = [&](const QString& text) {
        QLabel* heading = new QLabel(text);
        heading->setObjectName(QStringLiteral("KinkMetricsHeading"));
        layout->addWidget(heading);
    };

    addHeading(tr("Data"));
    _summaryLabel = new QLabel();
    _summaryLabel->setObjectName(QStringLiteral("KinkMetricsSummary"));
    _summaryLabel->setTextFormat(Qt::RichText);
    _summaryLabel->setWordWrap(true);
    layout->addWidget(_summaryLabel);

    _typesLabel = new QLabel();
    _typesLabel->setTextFormat(Qt::RichText);
    _typesLabel->setWordWrap(true);
    layout->addWidget(_typesLabel);

    addHeading(tr("Histogram"));
    _histogramPropertyBox = new QComboBox();
    _histogramPropertyBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    layout->addWidget(_histogramPropertyBox);
    _histogramWidget = new MetricsHistogramWidget();
    layout->addWidget(_histogramWidget);
    _histogramStatsLabel = new QLabel();
    _histogramStatsLabel->setObjectName(QStringLiteral("KinkMetricsHistogramStats"));
    _histogramStatsLabel->setWordWrap(true);
    layout->addWidget(_histogramStatsLabel);

    connect(_histogramPropertyBox, &QComboBox::activated, this, [this]() {
        QSettings().setValue(HistogramPropertySetting, _histogramPropertyBox->currentText());
        updateHistogram();
    });

    updateDisplay({});
    return panel;
}

/******************************************************************************
* Returns the particles container of the current output, or else the first
* property container.
******************************************************************************/
const PropertyContainer* MetricsSidePanel::primaryContainer() const
{
    const DataCollection* data = _state.data();
    if(!data)
        return nullptr;
    const PropertyContainer* first = nullptr;
    for(qsizetype i = 0; i < data->objects().size(); i++) {
        if(const PropertyContainer* container = dynamic_object_cast<PropertyContainer>(data->getObject(i))) {
            if(container->identifier() == QStringLiteral("particles"))
                return container;
            if(!first)
                first = container;
        }
    }
    return first;
}

/******************************************************************************
* Shows the given output of the selected pipeline.
******************************************************************************/
void MetricsSidePanel::updateDisplay(const PipelineFlowState& state)
{
    if(!_summaryLabel)
        return;
    _state = state;
    const DataCollection* data = _state.data();
    const QLocale locale;

    // Element counts of the root-level containers, and the cell.
    QString summary;
    if(data) {
        for(qsizetype i = 0; i < data->objects().size(); i++) {
            if(const PropertyContainer* container = dynamic_object_cast<PropertyContainer>(data->getObject(i)))
                summary += QStringLiteral("%1: <b>%2</b><br>").arg(container->objectTitle().toHtmlEscaped(), locale.toString((qlonglong)container->elementCount()));
        }
        if(const SimulationCell* cell = data->getObject<SimulationCell>()) {
            summary += tr("Cell: %1 × %2 × %3<br>Volume: %4")
                .arg(cell->cellVector1().length(), 0, 'f', 2)
                .arg(cell->cellVector2().length(), 0, 'f', 2)
                .arg(cell->cellVector3().length(), 0, 'f', 2)
                .arg(cell->is2D() ? cell->volume2D() : cell->volume3D(), 0, 'g', 6);
        }
    }
    _summaryLabel->setText(summary.isEmpty() ? tr("No pipeline output.") : summary);

    // Distribution of each typed property (particle types, structure types, ...): the most frequent types.
    QString types;
    QStringList histogramCandidates;
    if(const PropertyContainer* container = primaryContainer()) {
        const size_t total = container->elementCount();
        for(const Property* property : container->properties()) {
            if(property->isTypedProperty() && total != 0) {
                std::vector<int32_t> values(property->size());
                property->copyTo(values.begin());
                std::map<int, size_t> counts;
                for(int32_t v : values)
                    counts[v]++;
                std::vector<std::pair<int, size_t>> sorted(counts.begin(), counts.end());
                std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
                types += QStringLiteral("<b>%1</b><br>").arg(property->name().toHtmlEscaped());
                constexpr size_t maxRows = 6;
                size_t others = 0;
                for(size_t row = 0; row < sorted.size(); row++) {
                    if(row >= maxRows) { others += sorted[row].second; continue; }
                    const ElementType* type = property->elementType(sorted[row].first);
                    const QString name = type ? type->nameOrNumericId() : QString::number(sorted[row].first);
                    const QColor color = type ? QColor(type->color()) : _typesLabel->palette().color(QPalette::Mid);
                    types += QStringLiteral("<span style=\"color:%1\">■</span> %2 &nbsp;%3%<br>")
                        .arg(color.name(), name.toHtmlEscaped())
                        .arg(100.0 * sorted[row].second / total, 0, 'f', 1);
                }
                if(others)
                    types += tr("others &nbsp;%1%<br>").arg(100.0 * others / total, 0, 'f', 1);
            }
            else if(!property->isTypedProperty() && property->dataType() != Property::IntIdentifier
                    && property->dataType() != Property::IntSelection && property->componentCount() <= 3) {
                if(property->componentCount() == 1)
                    histogramCandidates.push_back(property->name());
                else {
                    for(size_t c = 0; c < property->componentCount(); c++) {
                        const QString componentName = c < (size_t)property->componentNames().size() ? property->componentNames()[c] : QString::number(c + 1);
                        histogramCandidates.push_back(property->name() + QStringLiteral(".") + componentName);
                    }
                }
            }
        }
    }
    _typesLabel->setText(types);
    _typesLabel->setVisible(!types.isEmpty());

    // Keep the property choice across frames; fall back to the remembered or a preferred one.
    if(histogramCandidates != [&]() { QStringList items; for(int i = 0; i < _histogramPropertyBox->count(); i++) items.push_back(_histogramPropertyBox->itemText(i)); return items; }()) {
        QString current = _histogramPropertyBox->currentText();
        if(current.isEmpty())
            current = QSettings().value(HistogramPropertySetting).toString();
        if(!histogramCandidates.contains(current)) {
            current.clear();
            for(const char* preferred : PreferredHistogramProperties) {
                if(histogramCandidates.contains(QString::fromLatin1(preferred))) { current = QString::fromLatin1(preferred); break; }
            }
            if(current.isEmpty()) {
                for(const QString& candidate : histogramCandidates) {
                    if(!candidate.startsWith(QStringLiteral("Position"))) { current = candidate; break; }
                }
            }
            if(current.isEmpty() && !histogramCandidates.empty())
                current = histogramCandidates.front();
        }
        _histogramPropertyBox->clear();
        _histogramPropertyBox->addItems(histogramCandidates);
        _histogramPropertyBox->setCurrentText(current);
    }
    _histogramPropertyBox->setEnabled(!histogramCandidates.empty());
    updateHistogram();
}

/******************************************************************************
* Recomputes the histogram of the property chosen in the combo box.
******************************************************************************/
void MetricsSidePanel::updateHistogram()
{
    const PropertyContainer* container = primaryContainer();
    const QString choice = _histogramPropertyBox->currentText();
    if(!container || choice.isEmpty()) {
        _histogramWidget->setHistogram({}, 0, 0);
        _histogramStatsLabel->clear();
        return;
    }

    // Resolve "Name" or "Name.Component".
    const Property* property = nullptr;
    size_t component = 0;
    for(const Property* p : container->properties()) {
        if(p->name() == choice) { property = p; break; }
        if(p->componentCount() > 1 && choice.startsWith(p->name() + QStringLiteral("."))) {
            const QString componentName = choice.mid(p->name().size() + 1);
            for(size_t c = 0; c < p->componentCount(); c++) {
                const QString name = c < (size_t)p->componentNames().size() ? p->componentNames()[c] : QString::number(c + 1);
                if(name == componentName) { property = p; component = c; break; }
            }
            if(property) break;
        }
    }
    if(!property || property->size() == 0) {
        _histogramWidget->setHistogram({}, 0, 0);
        _histogramStatsLabel->clear();
        return;
    }

    std::vector<double> values(property->size());
    property->copyComponentTo(values.begin(), component);
    const auto [minIt, maxIt] = std::minmax_element(values.begin(), values.end());
    const double minValue = *minIt, maxValue = *maxIt;
    std::vector<size_t> counts(HistogramBinCount, 0);
    double sum = 0, sumSquares = 0;
    const double range = maxValue - minValue;
    for(double v : values) {
        sum += v;
        sumSquares += v * v;
        size_t bin = range > 0 ? std::min<size_t>(HistogramBinCount - 1, static_cast<size_t>((v - minValue) / range * HistogramBinCount)) : HistogramBinCount / 2;
        counts[bin]++;
    }
    const double mean = sum / values.size();
    const double stddev = std::sqrt(std::max(0.0, sumSquares / values.size() - mean * mean));
    _histogramWidget->setHistogram(std::move(counts), minValue, maxValue);
    _histogramStatsLabel->setText(tr("mean %1 · σ %2").arg(mean, 0, 'g', 5).arg(stddev, 0, 'g', 4));
}

}   // End of namespace
