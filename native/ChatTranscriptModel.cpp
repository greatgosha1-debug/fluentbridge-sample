#include "ChatTranscriptModel.hpp"

int ChatTranscriptModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(messages_.size());
}

QVariant ChatTranscriptModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= messages_.size()) return {};
    const auto& msg = messages_.at(index.row());
    switch (role) {
        case SourceRole: return msg.source;
        case OriginalTextRole: return msg.originalText;
        case TranslatedTextRole: return msg.translatedText;
        case IsFinalRole: return msg.isFinal;
        default: return {};
    }
}

int ChatTranscriptModel::addOrUpdateMessage(const ChatMessage& msg) {
    // A source's open row may precede an update from the other source.
    // Never rewrite an older final message.
    for (int i = rowCount() - 1; i >= 0; --i) {
        if (messages_[i].source == msg.source && !messages_[i].isFinal) {
            messages_[i] = msg;
            emit dataChanged(index(i), index(i));
            return i;
        }
    }
    const int row = rowCount();
    beginInsertRows({}, row, row);
    messages_.append(msg);
    endInsertRows();
    return row;
}

QJsonObject ChatTranscriptModel::snapshot(int row) const {
    // Both the visible widgets and the check output consume these same roles.
    const auto i = index(row);
    return {{"type", "translation"}, {"row", row}, {"source", i.data(SourceRole).toString()},
            {"original", i.data(OriginalTextRole).toString()},
            {"translation", i.data(TranslatedTextRole).toString()},
            {"is_final", i.data(IsFinalRole).toBool()}};
}
