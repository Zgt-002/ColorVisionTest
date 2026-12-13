#pragma once

#include "bank.h"

#include <QElapsedTimer>
#include <QPixmap>
#include <QWidget>
#include <array>
#include <functional>
#include <optional>

class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class QTimer;

class MainWindow : public QWidget
{
public:
    explicit MainWindow(const QVector<QuestionBank> &banks, QWidget *parent = nullptr);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    // 每轮固定题图方向与选项顺序，切题和回看时复用。
    struct RoundQuestion {
        Question question;
        bool rotated;
        QStringList options;
        QString selected;
        qint64 remainingMs;
        qint64 answerTimeMs = 0;

        bool canAnswer() const { return selected.isEmpty() && remainingMs > 0; }
        const QString &correctAnswer() const { return rotated ? question.answer180 : question.answer; }
    };

    QWidget *makeSetupPage();
    QWidget *makeQuizPage();
    QWidget *makeResultPage();
    void startRound();
    void moveTo(int index);
    void showQuestion(bool entering = true);
    void scalePlate();
    void updateClock();
    void submit(int option);
    void showResults();
    void reviewQuestion(int index);
    void onQuestionClick(QPushButton *button, const std::function<void()> &action);

    QVector<QuestionBank> banks;
    QVector<RoundQuestion> round;
    int current = 0;
    int visit = 0;
    QElapsedTimer clock;
    qint64 roundLimitMs = 0;
    qint64 displayMs = 0;
    QPixmap plate;
    QStackedWidget *pages;
    QTimer *deadline;
    QTimer *advanceTimer;
    QComboBox *bankSelector;
    QSpinBox *timeLimit;
    QComboBox *rotationMode;
    QLabel *questionProgress;
    QLabel *timeRemaining;
    QLabel *plateImage;
    std::array<QPushButton *, 6> buttons;
    QPushButton *previous;
    QPushButton *next;
    QPushButton *finish;
    QLabel *feedback;
    QLabel *feedbackImage;
    QLabel *resultSummary;
    QTableWidget *resultTable;
    std::optional<Qt::SortOrder> answerTimeSort;
};
