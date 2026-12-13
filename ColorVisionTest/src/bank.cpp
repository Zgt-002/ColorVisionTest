#include "bank.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

static QString bankImagePath(const QDir &directory, const QJsonValue &value)
{
    // 图片路径以本版题库目录为基准，内置资源和外部文件共用这套格式。
    const auto relative = QDir::cleanPath(value.toString());
    if (relative.isEmpty() || relative == "." || relative == ".."
            || relative.startsWith("../") || QDir::isAbsolutePath(relative))
        return {};
    const auto path = directory.filePath(relative);
    return QImageReader(path).canRead() ? path : QString();
}

static QuestionBank readBank(const QDir &directory, QString &error)
{
    QFile file(directory.filePath("manifest.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("无法打开题库文件");
        return {};
    }
    const auto document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        error = QStringLiteral("题库 JSON 格式无效");
        return {};
    }

    const auto root = document.object();
    QuestionBank bank;
    bank.name = root.value("name").toString().trimmed();
    const auto entries = root.value("questions").toArray();
    if (bank.name.isEmpty() || entries.isEmpty()) {
        error = QStringLiteral("缺少题库名称或题目");
        return {};
    }
    QSet<QString> ids;
    for (const auto &entry : entries) {
        const auto item = entry.toObject();
        Question question;
        question.id = item.value("id").toString().trimmed();
        question.answer = item.value("answer").toString().trimmed();
        question.answer180 = item.value("answer180").toString().trimmed();
        for (const auto &value : item.value("choices").toArray()) {
            const auto choice = value.toString().trimmed();
            if (!choice.isEmpty() && !question.choices.contains(choice))
                question.choices.append(choice);
        }
        const auto position = QStringLiteral("第 %1 题").arg(bank.questions.size() + 1);
        if (question.id.isEmpty() || ids.contains(question.id)) {
            error = position + QStringLiteral("的编号缺失或重复");
            return {};
        }
        if (question.choices.size() < 6 || !question.choices.contains(question.answer)
                || !question.choices.contains(question.answer180)) {
            error = position + QStringLiteral("需要至少六个不同选项，并包含两个方向的正确答案");
            return {};
        }
        question.image = bankImagePath(directory, item.value("image"));
        if (question.image.isEmpty()) {
            error = position + QStringLiteral("的题图无效");
            return {};
        }
        if (item.contains("choiceImages")) {
            const auto images = item.value("choiceImages").toObject();
            for (const auto &choice : question.choices) {
                if (!images.contains(choice))
                    continue;
                const auto path = bankImagePath(directory, images.value(choice));
                if (path.isEmpty()) {
                    error = position + QStringLiteral("的选项图无效（%1）").arg(choice);
                    return {};
                }
                question.choiceImages.insert(choice, path);
            }
            // 两个方向的正确答案均需有图示，图文混合时还要能各抽取三项。
            const int imageCount = question.choiceImages.size();
            const int textCount = question.choices.size() - imageCount;
            if (!question.choiceImages.contains(question.answer)
                    || !question.choiceImages.contains(question.answer180)
                    || (textCount > 0 && (imageCount < 3 || textCount < 3))) {
                error = position + QStringLiteral("的图形选项或文字干扰项不足，或正确答案缺少图示");
                return {};
            }
        }
        ids.insert(question.id);
        bank.questions.append(question);
    }
    return bank;
}

QVector<QuestionBank> loadBanks(const QString &extraBankDirectory, QStringList &errors)
{
    QVector<QuestionBank> banks;
    QHash<QString, int> loaded;
    // 同名目录优先采用可用的内置题库，外部目录用于补充。
    const QStringList roots{QStringLiteral(":/banks"), extraBankDirectory};
    for (const auto &root : roots) {
        const auto folders = QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const auto &folder : folders) {
            if (loaded.contains(folder.fileName()))
                continue;
            QString error;
            auto bank = readBank(QDir(folder.filePath()), error);
            if (!error.isEmpty()) {
                errors.append(QStringLiteral("%1：%2").arg(folder.fileName(), error));
                continue;
            }
            loaded.insert(folder.fileName(), banks.size());
            banks.append(bank);
        }
    }
    // 混合题库合并两版全部题目，出题顺序由每轮测试生成。
    const auto fifth = loaded.constFind(QStringLiteral("edition5"));
    const auto sixth = loaded.constFind(QStringLiteral("edition6"));
    if (fifth != loaded.cend() && sixth != loaded.cend()) {
        banks.append({QStringLiteral("第 5 版 + 第 6 版"),
                      banks.at(*fifth).questions + banks.at(*sixth).questions});
    }
    return banks;
}
