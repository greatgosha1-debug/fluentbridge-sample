#pragma once

#include <QHash>
#include <QJsonObject>
#include <QLabel>

class TranscriptWindow : public QWidget {
public:
    TranscriptWindow();
    void setStatus(const QString& text);
    void display(const QJsonObject& row);
    bool matches(const QJsonObject& row) const;
    bool hasReadableText() const;

private:
    struct Panel {
        QLabel *original, *translation, *state;
    };
    QHash<QString, Panel> panels_;
    QLabel* status_;
};
