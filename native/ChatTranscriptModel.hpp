#pragma once

#include <QAbstractListModel>
#include <QJsonObject>

struct ChatMessage {
    QString source;
    QString originalText;
    QString translatedText;
    bool isFinal;
};

class ChatTranscriptModel : public QAbstractListModel {
public:
    enum MessageRoles {
        SourceRole = Qt::UserRole + 1, OriginalTextRole, TranslatedTextRole, IsFinalRole
    };
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    int addOrUpdateMessage(const ChatMessage& msg);
    QJsonObject snapshot(int row) const;

private:
    QVector<ChatMessage> messages_;
};
