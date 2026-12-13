#pragma once

#include <QHash>
#include <QStringList>
#include <QVector>

struct Question {
    QString id;
    QString image;
    // 按原方向和旋转 180° 分别配置正确答案，包括旋转后答案相同的题。
    QString answer;
    QString answer180;
    // 候选池可多于六项，有图片映射的候选项显示图示。
    QStringList choices;
    QHash<QString, QString> choiceImages;
};

struct QuestionBank {
    QString name;
    QVector<Question> questions;
};

QVector<QuestionBank> loadBanks(const QString &extraBankDirectory, QStringList &errors);
