#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QVariant>

static QString validateGame(const Game &game)
{
    if (game.id < 1 || game.id > 1'000'000) {
        return QStringLiteral("ID должен быть от 1 до 1 000 000.");
    }

    if (game.title.isEmpty() || game.title.size() > 100) {
        return QStringLiteral("Название должно содержать от 1 до 100 единиц UTF-16.");
    }

    if (game.genre.isEmpty() || game.genre.size() > 50) {
        return QStringLiteral("Категория должна содержать от 1 до 50 единиц UTF-16.");
    }

    if (game.rating < 0 || game.rating > 10) {
        return QStringLiteral("Оценка должна быть от 0 до 10.");
    }

    return {};
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    connect(ui->addButton, &QPushButton::clicked,
            this, &MainWindow::addGame);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::addGame()
{
    if (games.size() >= 10'000) {
        QMessageBox::warning(this, QStringLiteral("Добавление игры"),
                             QStringLiteral("В каталоге уже 10 000 записей."));
        return;
    }

    int maxId = 0;
    for (const Game &game : games) {
        if (game.id > maxId) {
            maxId = game.id;
        }
    }

    Game candidate;
    candidate.id = maxId + 1;
    candidate.title = ui->titleEdit->text().trimmed();
    candidate.genre = ui->genreEdit->text().trimmed();
    candidate.rating = ui->ratingSpin->value();
    candidate.finished = ui->finishedCheck->isChecked();

    const QString error = validateGame(candidate);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Добавление игры"), error);
        return;
    }

    games.append(candidate);
    refreshGamesList();

    ui->titleEdit->clear();
    ui->genreEdit->clear();
    ui->ratingSpin->setValue(0);
    ui->finishedCheck->setChecked(false);
    ui->titleEdit->setFocus();
}

void MainWindow::refreshGamesList()
{
    ui->gamesList->clear();

    for (const Game &game : games) {
        const QString status = game.finished
                                   ? QStringLiteral("Пройдена")
                                   : QStringLiteral("Не пройдена");

        const QString text = QStringLiteral("#%1 · %2 · %3 · %4/10 · %5")
                                 .arg(game.id)
                                 .arg(game.title)
                                 .arg(game.genre)
                                 .arg(game.rating)
                                 .arg(status);

        auto *item = new QListWidgetItem(text, ui->gamesList);
        item->setData(Qt::UserRole, game.id);
    }
}