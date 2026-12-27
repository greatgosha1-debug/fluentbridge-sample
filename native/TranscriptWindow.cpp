#include "TranscriptWindow.hpp"

#include <QBoxLayout>
#include <QPainter>

namespace {
QLabel* label(const QString& text, const QString& style) {
    auto* result = new QLabel(text);
    result->setTextFormat(Qt::PlainText);
    result->setStyleSheet(style);
    return result;
}

// Draw the mark locally so the demo needs no image, font or web assets.
QPixmap mark() {
    QPixmap image(44, 44);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(QColor("#126852"));
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(0, 0, 44, 44, 12, 12);
    painter.setPen(QPen(Qt::white, 3, Qt::SolidLine, Qt::RoundCap));
    const int heights[] = {3, 7, 12, 5, 9};
    for (int i = 0; i < 5; ++i)
        painter.drawLine(10 + 6 * i, 22 - heights[i], 10 + 6 * i, 22 + heights[i]);
    return image;
}
}

TranscriptWindow::TranscriptWindow() {
    setWindowTitle("FluentBridge  /  Local sample");
    resize(790, 540);
    setMinimumWidth(560);
    setStyleSheet("QWidget { background: #f3f6f5; color: #132f32; font: 15px 'Segoe UI'; }"
                  "QLabel { background: transparent; }"
                  "QFrame#panel { background: white; border-radius: 16px; border: 1px solid #dbe4e2; }");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(32, 28, 32, 24);
    layout->setSpacing(16);

    auto* header = new QHBoxLayout;
    header->setSpacing(14);
    auto* logo = new QLabel;
    logo->setPixmap(mark());
    header->addWidget(logo);
    header->addWidget(label("FluentBridge", "font-size: 25px; font-weight: 700;"));
    header->addStretch();
    header->addWidget(label("English   →   French", "font-size: 16px; font-weight: 600;"));
    layout->addLayout(header);
    layout->addSpacing(4);

    // A separate panel for each input keeps source identity stable regardless
    // of which recognizer replies first.
    for (const QString source : {QString("Microphone"), QString("System")}) {
        auto* frame = new QFrame;
        frame->setObjectName("panel");
        auto* content = new QVBoxLayout(frame);
        content->setContentsMargins(24, 18, 24, 22);
        content->setSpacing(7);
        auto* heading = new QHBoxLayout;
        const bool mic = source == "Microphone";
        heading->addWidget(label(source, mic
            ? "font-weight: 700; color: #116d56;" : "font-weight: 700; color: #5452a1;"));
        heading->addStretch();
        auto* state = label("Waiting", "color: #53696a; font-size: 13px;");
        heading->addWidget(state);
        content->addLayout(heading);
        content->addSpacing(5);
        auto* original = label("Listening for sample audio…", "font-size: 17px; color: #53696a;");
        auto* translated = label("—", "font-size: 24px; font-weight: 600;");
        for (auto* value : {original, translated}) {
            value->setWordWrap(true);
            value->setTextInteractionFlags(Qt::TextSelectableByMouse);
            content->addWidget(value);
        }
        layout->addWidget(frame, 1);
        panels_.insert(source, {original, translated, state});
    }

    auto* footer = new QHBoxLayout;
    status_ = label("Connecting…", "font-weight: 600; color: #116d56;");
    footer->addWidget(status_, 1);
    footer->addWidget(label("Synthetic audio   /   Local session", "color: #53696a; font-size: 13px;"));
    layout->addLayout(footer);
}

void TranscriptWindow::setStatus(const QString& text) {
    status_->setText(text);
    layout()->activate();
}

bool TranscriptWindow::hasReadableText() const {
    // Stored strings can match even when the platform has no usable fonts.
    for (const auto* item : findChildren<QLabel*>()) {
        const auto metrics = item->fontMetrics();
        for (QChar ch : item->text()) {
            if (!ch.isSpace() && !metrics.inFont(ch)) return false;
        }
    }
    return true;
}

void TranscriptWindow::display(const QJsonObject& row) {
    const auto panel = panels_.value(row["source"].toString());
    panel.original->setText(row["original"].toString());
    panel.translation->setText(row["translation"].toString());
    panel.state->setText(row["is_final"].toBool() ? "Final" : "Interim");
}

bool TranscriptWindow::matches(const QJsonObject& row) const {
    const auto panel = panels_.value(row["source"].toString());
    return panel.original->isVisible() && panel.translation->isVisible() && panel.state->isVisible()
        && panel.original->text() == row["original"].toString()
        && panel.translation->text() == row["translation"].toString()
        && panel.state->text() == (row["is_final"].toBool() ? "Final" : "Interim");
}
