#include "window.h"

#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTimer>
#include <QTransform>
#include <QVBoxLayout>

#include <algorithm>
#include <limits>
#include <numeric>

namespace {
enum Page { Setup, Quiz, Results };
enum class RotationMode { Rotated, Upright, Random };
constexpr int correctFeedbackMs = 1000;
constexpr int incorrectFeedbackMs = 2000;
constexpr int answerTimeColumn = 5;

QString formatAnswerTime(qint64 totalMs, int answers = 1)
{
    // 由原始毫秒直接算到百分之一秒，避免先舍入每题再求平均。
    const qint64 millisecondsPerHundredth = qint64(answers) * 10;
    const qint64 hundredths = (totalMs + millisecondsPerHundredth / 2) / millisecondsPerHundredth;
    return QStringLiteral("%1.%2").arg(hundredths / 100).arg(hundredths % 100, 2, 10, QLatin1Char('0'));
}

QLabel *heading(const QString &text)
{
    auto *label = new QLabel(text);
    label->setObjectName("heading");
    return label;
}
}

MainWindow::MainWindow(const QVector<QuestionBank> &availableBanks, QWidget *parent)
    : QWidget(parent), banks(availableBanks), pages(new QStackedWidget(this)),
      deadline(new QTimer(this)), advanceTimer(new QTimer(this))
{
    setObjectName("mainWindow");
    setWindowTitle(tr("色觉识别测试"));
    resize(880, 720);
    setMinimumSize(640, 520);
    setStyleSheet(R"(
        QWidget#mainWindow { background: #f3f6f6; }
        QLabel, QComboBox, QSpinBox, QPushButton, QTableWidget { color: #1d353a; font-size: 15px; }
        QLabel#heading { font-size: 30px; font-weight: bold; }
        QLabel#bankDetails, QLabel#questionProgress { color: #506b71; }
        QLabel#timeRemaining { color: #0c6767; font-size: 18px; font-weight: bold; }
        QFrame#setupCard, QLabel#plateImage, QTableWidget {
            background: white; border: 1px solid #d6e0e0; border-radius: 10px;
        }
        QComboBox, QSpinBox { background: white; min-height: 32px; padding: 2px 6px; }
        QComboBox QAbstractItemView { background: white; color: #1d353a; }
        QPushButton {
            background: white; border: 1px solid #bdcece; border-radius: 7px;
            padding: 6px 12px; min-height: 30px;
        }
        QPushButton:hover { background: #e9f3f2; border-color: #68928e; }
        QPushButton:focus { border: 2px solid #197972; }
        QPushButton:pressed { background: #cfe6e3; }
        QPushButton:disabled { color: #506166; background: #f6f8f8; }
        QPushButton#startButton, QPushButton#restartButton {
            background: #126e68; color: white; border-color: #126e68; font-weight: bold;
        }
        QPushButton#startButton:hover, QPushButton#restartButton:hover { background: #0b5f59; }
        QPushButton#startButton:disabled { background: #798f92; border-color: #798f92; }
        QLabel#resultSummary { font-size: 18px; }
        QLabel#feedback { font-weight: bold; }
        QTableWidget { gridline-color: #dce5e5; alternate-background-color: #f4f8f8; }
        QHeaderView::section {
            background: #e7efef; color: #26494c; padding: 5px 8px; border: none;
        }
        QHeaderView::section:horizontal { border-right: 1px solid #bdcece; }
    )");

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 18, 24, 18);
    layout->addWidget(pages);
    pages->setObjectName("pages");
    pages->addWidget(makeSetupPage());
    pages->addWidget(makeQuizPage());
    pages->addWidget(makeResultPage());
    // 题图显示截止和作答后自动跳转分别计时。
    deadline->setSingleShot(true);
    deadline->setTimerType(Qt::PreciseTimer);
    connect(deadline, &QTimer::timeout, this, &MainWindow::updateClock);
    advanceTimer->setSingleShot(true);
    advanceTimer->setTimerType(Qt::PreciseTimer);
    connect(advanceTimer, &QTimer::timeout, this, [this] { moveTo(current + 1); });
}

QWidget *MainWindow::makeSetupPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    auto *card = new QFrame;
    card->setObjectName("setupCard");
    card->setMinimumWidth(460);
    card->setMaximumWidth(600);
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *form = new QGridLayout(card);
    form->setContentsMargins(32, 28, 32, 28);
    form->setHorizontalSpacing(22);
    form->setVerticalSpacing(16);
    form->setColumnStretch(1, 1);
    form->addWidget(heading(tr("色觉识别测试")), 0, 0, 1, 2);
    auto *instructions = new QLabel(tr("请按图片当前的方向，从六个选项中选择答案。"));
    instructions->setWordWrap(true);
    form->addWidget(instructions, 1, 0, 1, 2);
    form->setRowMinimumHeight(2, 9);
    form->addWidget(new QLabel(tr("测试图册")), 3, 0);
    bankSelector = new QComboBox;
    bankSelector->setObjectName("bankSelector");
    for (const QuestionBank &bank : banks)
        bankSelector->addItem(bank.name);
    form->addWidget(bankSelector, 3, 1);
    form->addWidget(new QLabel(tr("每题限时")), 4, 0);
    timeLimit = new QSpinBox;
    timeLimit->setObjectName("timeLimit");
    timeLimit->setRange(1, std::numeric_limits<int>::max());
    timeLimit->setValue(10);
    timeLimit->setSuffix(tr(" 秒"));
    form->addWidget(timeLimit, 4, 1);
    form->addWidget(new QLabel(tr("题图旋转")), 5, 0);
    rotationMode = new QComboBox;
    rotationMode->setObjectName("rotationMode");
    rotationMode->addItem(tr("正常"), int(RotationMode::Upright));
    rotationMode->addItem(tr("旋转"), int(RotationMode::Rotated));
    rotationMode->addItem(tr("随机"), int(RotationMode::Random));
    rotationMode->setCurrentIndex(rotationMode->findData(int(RotationMode::Random)));
    form->addWidget(rotationMode, 5, 1);
    auto *details = new QLabel;
    details->setObjectName("bankDetails");
    details->setWordWrap(true);
    auto *start = new QPushButton(tr("开始测试"));
    start->setObjectName("startButton");
    const auto updateBank = [this, details, start](int index) {
        const int count = index < 0 ? 0 : banks.at(index).questions.size();
        details->setText(count ? tr("本轮共 %1 题。超时将记为未作答并进入下一题。").arg(count)
                               : tr("没有可用题目。"));
        start->setEnabled(count > 0);
    };
    connect(bankSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateBank);
    updateBank(bankSelector->currentIndex());
    form->addWidget(details, 6, 0, 1, 2);
    form->addWidget(start, 7, 0, 1, 2);
    connect(start, &QPushButton::clicked, this, &MainWindow::startRound);
    layout->addStretch();
    layout->addWidget(card, 0, Qt::AlignHCenter);
    layout->addStretch();
    return page;
}

QWidget *MainWindow::makeQuizPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(12);
    auto *status = new QHBoxLayout;
    questionProgress = new QLabel;
    questionProgress->setObjectName("questionProgress");
    timeRemaining = new QLabel;
    timeRemaining->setObjectName("timeRemaining");
    status->addWidget(questionProgress);
    status->addStretch();
    status->addWidget(timeRemaining);
    status->addSpacing(12);
    finish = new QPushButton(tr("结束测试"));
    finish->setObjectName("finishButton");
    connect(finish, &QPushButton::clicked, this, [this] { moveTo(round.size()); });
    status->addWidget(finish);
    layout->addLayout(status);
    plateImage = new QLabel;
    plateImage->setObjectName("plateImage");
    plateImage->setAccessibleName(tr("测试题图"));
    plateImage->setAlignment(Qt::AlignCenter);
    plateImage->setContentsMargins(8, 8, 8, 8);
    plateImage->setMinimumSize(200, 160);
    plateImage->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    plateImage->installEventFilter(this);
    layout->addWidget(plateImage, 1);

    auto *options = new QGridLayout;
    options->setSpacing(8);
    for (int index = 0; index < int(buttons.size()); ++index) {
        auto *button = new QPushButton;
        buttons[index] = button;
        button->setObjectName(QStringLiteral("answer%1").arg(index));
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        options->addWidget(button, index / 3, index % 3);
        options->setColumnStretch(index % 3, 1);
        button->setIconSize(QSize(118, 48));
        onQuestionClick(button, [this, index] { submit(index); });
    }
    layout->addLayout(options);
    auto *navigation = new QHBoxLayout;
    previous = new QPushButton(tr("上一题"));
    previous->setObjectName("previousButton");
    next = new QPushButton;
    next->setObjectName("nextButton");
    feedback = new QLabel;
    feedback->setObjectName("feedback");
    feedback->setWordWrap(true);
    feedbackImage = new QLabel;
    feedbackImage->setObjectName("feedbackImage");
    navigation->addWidget(previous);
    navigation->addStretch();
    navigation->addWidget(feedback);
    navigation->addWidget(feedbackImage);
    navigation->addStretch();
    navigation->addWidget(next);
    onQuestionClick(previous, [this] { moveTo(current - 1); });
    onQuestionClick(next, [this] { moveTo(current + 1); });
    layout->addLayout(navigation);
    return page;
}

QWidget *MainWindow::makeResultPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setSpacing(16);
    auto *top = new QHBoxLayout;
    top->addWidget(heading(tr("测试结果")));
    top->addStretch();
    auto *review = new QPushButton(tr("回看题目"));
    review->setObjectName("reviewButton");
    connect(review, &QPushButton::clicked, this, [this] { reviewQuestion(round.size() - 1); });
    top->addWidget(review);
    auto *restart = new QPushButton(tr("重新测试"));
    restart->setObjectName("restartButton");
    connect(restart, &QPushButton::clicked, this, [this] { pages->setCurrentIndex(Setup); });
    top->addWidget(restart);
    layout->addLayout(top);
    resultSummary = new QLabel;
    resultSummary->setObjectName("resultSummary");
    resultSummary->setWordWrap(true);
    layout->addWidget(resultSummary);
    resultTable = new QTableWidget(0, 6);
    resultTable->setObjectName("resultTable");
    resultTable->setIconSize(QSize(100, 44));
    resultTable->setHorizontalHeaderLabels({tr("题图编号"), tr("显示方向"), tr("你的答案"),
                                           tr("正确答案"), tr("结果"), tr("答题用时（秒）")});
    resultTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    resultTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    resultTable->setAlternatingRowColors(true);
    resultTable->setShowGrid(false);
    auto *header = resultTable->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    header->setSectionsClickable(true);
    header->setToolTip(tr("点击答题用时表头切换排序。拖动分隔线调整列宽，双击分隔线按内容调整。"));
    connect(header, &QHeaderView::sectionClicked, this, [this, header](int column) {
        if (column != answerTimeColumn) {
            if (answerTimeSort)
                header->setSortIndicator(answerTimeColumn, *answerTimeSort);
            return;
        }
        answerTimeSort = answerTimeSort == Qt::AscendingOrder ? Qt::DescendingOrder : Qt::AscendingOrder;
        header->setSortIndicator(answerTimeColumn, *answerTimeSort);
        header->setSortIndicatorShown(true);
        showResults();
    });
    connect(resultTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        reviewQuestion(resultTable->item(row, 0)->data(Qt::UserRole).toInt());
    });
    layout->addWidget(resultTable, 1);
    return page;
}

void MainWindow::onQuestionClick(QPushButton *button, const std::function<void()> &action)
{
    // 若按下后界面已切题，松开时忽略旧题的点击。
    connect(button, &QPushButton::pressed, this, [this, button] {
        button->setProperty("pressedVisit", visit);
    });
    connect(button, &QPushButton::clicked, this, [this, button, action] {
        if (pages->currentIndex() == Quiz && button->property("pressedVisit").toInt() == visit)
            action();
    });
}

void MainWindow::startRound()
{
    auto &random = *QRandomGenerator::global();
    const auto &bank = banks.at(bankSelector->currentIndex());
    roundLimitMs = qint64(timeLimit->value()) * 1000;
    const auto mode = static_cast<RotationMode>(rotationMode->currentData().toInt());
    round.clear();
    for (const auto &question : bank.questions) {
        // 保证两个方向的答案都能选到，再按实际显示方向判分。
        QStringList options{question.answer};
        if (question.answer180 != question.answer)
            options.append(question.answer180);
        QStringList others = question.choices;
        for (const auto &answer : options)
            others.removeAll(answer);
        std::shuffle(others.begin(), others.end(), random);
        const int optionCount = int(buttons.size());
        if (!question.choiceImages.isEmpty() && question.choiceImages.size() < question.choices.size()) {
            // 图文混合题各取三个图示和三个文字或数字。
            QStringList images;
            QStringList text;
            for (const auto &choice : others) {
                if (question.choiceImages.contains(choice))
                    images.append(choice);
                else
                    text.append(choice);
            }
            const int imageCount = optionCount / 2;
            options.append(images.mid(0, imageCount - options.size()));
            options.append(text.mid(0, optionCount - imageCount));
        } else {
            options.append(others.mid(0, optionCount - options.size()));
        }
        std::shuffle(options.begin(), options.end(), random);
        const bool rotated = mode == RotationMode::Rotated
                || (mode == RotationMode::Random && random.bounded(2) != 0);
        round.append({question, rotated, options, {}, roundLimitMs});
    }
    std::shuffle(round.begin(), round.end(), random);
    current = 0;
    finish->setText(tr("结束测试"));
    pages->setCurrentIndex(Quiz);
    showQuestion();
    buttons.front()->setFocus();
}

void MainWindow::moveTo(int index)
{
    deadline->stop();
    advanceTimer->stop();
    if (clock.isValid()) {
        auto &item = round[current];
        // 离开未作答题时扣除本次停留，返回后按剩余时间续答。
        if (item.canAnswer())
            item.remainingMs = qMax<qint64>(0, item.remainingMs - clock.elapsed());
        clock.invalidate();
    }
    if (index == round.size()) {
        // 到达末题之后或手动结束时，锁定本轮尚未作答的题。
        for (auto &item : round)
            item.remainingMs = 0;
        showResults();
        return;
    }
    current = index;
    showQuestion();
}

void MainWindow::showQuestion(bool entering)
{
    ++visit;
    const auto &item = round.at(current);
    const auto &question = item.question;
    const auto &correct = item.correctAnswer();
    const bool open = item.canAnswer();
    // 提交答案后只更新反馈，计时沿用进入本题时的起点。
    if (entering) {
        plate = QPixmap(question.image);
        if (item.rotated)
            plate = plate.transformed(QTransform().rotate(180));
        scalePlate();
        // 续答使用剩余时间，已锁定题的回看按本轮配置显示题图。
        displayMs = open ? item.remainingMs : roundLimitMs;
    }
    questionProgress->setText(tr("第 %1 / %2 题").arg(current + 1).arg(round.size()));
    previous->setEnabled(current > 0);
    next->setText(current + 1 == round.size() ? tr("查看结果") : tr("下一题"));

    for (int i = 0; i < int(buttons.size()); ++i) {
        auto *button = buttons[i];
        const auto &choice = item.options.at(i);
        const auto image = question.choiceImages.value(choice);
        QIcon icon;
        if (!image.isEmpty()) {
            icon.addFile(image);
            // 作答后即使按钮禁用，图形也保持原样以便核对。
            icon.addFile(image, {}, QIcon::Disabled);
        }
        button->setIcon(icon);
        const bool right = !open && choice == correct;
        const bool wrong = !open && choice == item.selected && choice != correct;
        const QString indicator = right ? QStringLiteral("✓") : wrong ? QStringLiteral("✗") : QString();
        QString text = image.isEmpty() ? choice : QString();
        if (!indicator.isEmpty())
            text = text.isEmpty() ? indicator : indicator + QStringLiteral("  ") + text;
        button->setText(text);
        button->setProperty("choice", choice);
        QString name = tr("选项 %1，%2").arg(QChar('A' + i)).arg(choice);
        if (right)
            name += tr("，正确答案");
        if (wrong)
            name += tr("，所选答案错误");
        button->setAccessibleName(name);
        button->setEnabled(open);
        if (right)
            button->setStyleSheet("border: 2px solid #126e68; background: #e2f4f0; color: #124942;");
        else if (wrong)
            button->setStyleSheet("border: 2px dashed #a24931; background: #faece7; color: #732d1a;");
        else
            button->setStyleSheet({});
    }

    feedbackImage->clear();
    feedbackImage->hide();
    if (open) {
        feedback->clear();
    } else {
        QString message;
        if (item.selected.isEmpty())
            message = tr("未作答");
        else
            message = item.selected == correct ? tr("回答正确") : tr("回答错误");
        if (item.selected != correct) {
            const QString image = question.choiceImages.value(correct);
            if (image.isEmpty()) {
                message += tr("，正确答案为 %1").arg(correct);
            } else {
                message += tr("，正确答案");
                const qreal ratio = feedbackImage->devicePixelRatioF();
                QPixmap preview = QPixmap(image).scaled(QSize(86, 40) * ratio, Qt::KeepAspectRatio,
                                                        Qt::SmoothTransformation);
                preview.setDevicePixelRatio(ratio);
                feedbackImage->setPixmap(preview);
                feedbackImage->setAccessibleName(correct);
                feedbackImage->show();
            }
        }
        feedback->setText(message);
    }
    if (entering)
        clock.start();
    updateClock();
}

void MainWindow::scalePlate()
{
    if (plate.isNull())
        return;
    const qreal ratio = plateImage->devicePixelRatioF();
    QPixmap scaled = plate.scaled(plateImage->contentsRect().size() * ratio,
                                  Qt::KeepAspectRatio, Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(ratio);
    plateImage->setPixmap(scaled);
}

bool MainWindow::eventFilter(QObject *object, QEvent *event)
{
    if (object == plateImage && event->type() == QEvent::Resize)
        scalePlate();
    return QWidget::eventFilter(object, event);
}

void MainWindow::updateClock()
{
    const qint64 remaining = displayMs - clock.elapsed();
    const bool open = round.at(current).canAnswer();
    if (remaining <= 0) {
        // 作答阶段超时后切题，反馈或回看阶段到期时只隐藏题图。
        if (open) {
            moveTo(current + 1);
        } else {
            plate = {};
            plateImage->setText(tr("本次题图显示已结束"));
            timeRemaining->setText(tr("题图已隐藏"));
            clock.invalidate();
            deadline->stop();
        }
        return;
    }
    const qint64 seconds = (remaining + 999) / 1000;
    timeRemaining->setText((open ? tr("剩余 %1 秒") : tr("题图剩余 %1 秒")).arg(seconds));
    // 只等到下一次秒数变化，单次定时不超过一秒。
    deadline->start(int(remaining - (seconds - 1) * 1000));
}

void MainWindow::submit(int option)
{
    auto &item = round[current];
    if (!item.canAnswer())
        return;
    // 即使超时事件还没处理，也按实际经过的时间判定作答是否有效。
    const qint64 elapsed = clock.elapsed();
    if (elapsed >= item.remainingMs) {
        moveTo(current + 1);
        return;
    }
    // 前几次停留已从剩余时长扣除，提交时恢复累计值并加上本次停留。
    item.answerTimeMs = roundLimitMs - item.remainingMs + elapsed;
    item.selected = item.options.at(option);
    showQuestion(false);
    next->setFocus();
    advanceTimer->start(item.selected == item.correctAnswer() ? correctFeedbackMs : incorrectFeedbackMs);
}

void MainWindow::showResults()
{
    const bool firstResults = resultTable->rowCount() == 0;
    int correct = 0;
    int unanswered = 0;
    qint64 totalAnswerMs = 0;
    // 只排列结果表的行索引，保留本轮出题顺序。
    QVector<int> order(round.size());
    std::iota(order.begin(), order.end(), 0);
    if (answerTimeSort) {
        const bool fastestFirst = *answerTimeSort == Qt::AscendingOrder;
        std::stable_sort(order.begin(), order.end(), [this, fastestFirst](int leftIndex, int rightIndex) {
            const auto &left = round.at(leftIndex);
            const auto &right = round.at(rightIndex);
            const bool leftAnswered = !left.selected.isEmpty();
            const bool rightAnswered = !right.selected.isEmpty();
            // 升降序都将未作答的题排在末尾。
            if (leftAnswered != rightAnswered)
                return leftAnswered;
            if (!leftAnswered)
                return false;
            return fastestFirst ? left.answerTimeMs < right.answerTimeMs
                                : left.answerTimeMs > right.answerTimeMs;
        });
    }
    resultTable->setRowCount(order.size());
    for (int row = 0; row < order.size(); ++row) {
        const int questionIndex = order.at(row);
        const auto &response = round.at(questionIndex);
        const auto &question = response.question;
        const auto &answer = response.correctAnswer();
        QString outcome;
        QString answerTime = QStringLiteral("—");
        if (response.selected.isEmpty()) {
            ++unanswered;
            outcome = tr("未作答");
        } else {
            totalAnswerMs += response.answerTimeMs;
            answerTime = formatAnswerTime(response.answerTimeMs);
            if (response.selected == answer) {
                ++correct;
                outcome = tr("正确");
            } else {
                outcome = tr("错误");
            }
        }
        const QStringList values{question.id, response.rotated ? tr("旋转 180°") : tr("原方向"),
                                 response.selected.isEmpty() ? tr("未作答") : response.selected,
                                 answer, outcome, answerTime};
        for (int column = 0; column < values.size(); ++column) {
            const auto &value = values.at(column);
            auto *cell = new QTableWidgetItem;
            const auto image = question.choiceImages.value(value);
            if ((column == 2 || column == 3) && !image.isEmpty()) {
                cell->setIcon(QIcon(image));
                cell->setData(Qt::AccessibleTextRole, value);
            } else {
                cell->setText(value);
            }
            if (column == 0)
                cell->setData(Qt::UserRole, questionIndex);
            resultTable->setItem(row, column, cell);
        }
    }
    // 答对和答错都参与平均，未答与超时题不参与。
    const int answered = round.size() - unanswered;
    const QString average = answered > 0 ? tr("%1 秒").arg(formatAnswerTime(totalAnswerMs, answered))
                                         : QStringLiteral("—");
    resultSummary->setText(tr("答对 %1 题　 答错 %2 题　 未作答 %3 题　 平均答题用时 %4")
                               .arg(correct).arg(answered - correct).arg(unanswered).arg(average));
    pages->setCurrentIndex(Results);
    // 首次显示结果时分配列宽，随后保留手动调整的宽度。
    if (firstResults) {
        resultTable->resizeColumnsToContents();
        resultTable->setColumnWidth(2, qMax(resultTable->columnWidth(2), resultTable->columnWidth(3)));
        const int columns = resultTable->columnCount();
        const int remaining = resultTable->viewport()->width() - resultTable->horizontalHeader()->length();
        const int padding = qMax(0, remaining - 8) / columns;
        for (int column = 0; column < columns; ++column)
            resultTable->setColumnWidth(column, resultTable->columnWidth(column) + padding);
    }
    resultTable->resizeRowsToContents();
    resultTable->scrollToTop();
}

void MainWindow::reviewQuestion(int index)
{
    finish->setText(tr("返回结果"));
    pages->setCurrentIndex(Quiz);
    moveTo(index);
}
