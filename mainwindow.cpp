#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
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
    connect(ui->editButton, &QPushButton::clicked,
            this, &MainWindow::editGame);
    connect(ui->deleteButton, &QPushButton::clicked,
            this, &MainWindow::deleteGame);
    connect(ui->gamesList, &QListWidget::itemSelectionChanged,
            this, &MainWindow::updateGameSelection);

    updateGameSelection();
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

    const Game candidate = readGameFromForm(maxId + 1);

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

Game MainWindow::readGameFromForm(int id) const
{
    Game game;
    game.id = id;
    game.title = ui->titleEdit->text().trimmed();
    game.genre = ui->genreEdit->text().trimmed();
    game.rating = ui->ratingSpin->value();
    game.finished = ui->finishedCheck->isChecked();
    return game;
}

qsizetype MainWindow::selectedGameIndex() const
{
    const auto selectedItems = ui->gamesList->selectedItems();
    if (selectedItems.isEmpty()) {
        return -1;
    }

    const int selectedId = selectedItems.first()->data(Qt::UserRole).toInt();

    for (qsizetype i = 0; i < games.size(); ++i) {
        if (games.at(i).id == selectedId) {
            return i;
        }
    }

    return -1;
}

void MainWindow::updateGameSelection()
{
    const qsizetype index = selectedGameIndex();
    const bool hasSelection = index >= 0;

    ui->editButton->setEnabled(hasSelection);
    ui->deleteButton->setEnabled(hasSelection);

    if (!hasSelection) {
        return;
    }

    const Game &game = games.at(index);
    ui->titleEdit->setText(game.title);
    ui->genreEdit->setText(game.genre);
    ui->ratingSpin->setValue(game.rating);
    ui->finishedCheck->setChecked(game.finished);
}

void MainWindow::editGame()
{
    const qsizetype index = selectedGameIndex();
    if (index < 0) {
        return;
    }

    const Game candidate = readGameFromForm(games.at(index).id);
    const QString error = validateGame(candidate);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Изменение игры"), error);
        return;
    }

    games[index] = candidate;
    refreshGamesList(candidate.id);
}

void MainWindow::deleteGame()
{
    const qsizetype index = selectedGameIndex();
    if (index < 0) {
        return;
    }

    const Game &game = games.at(index);
    const auto answer = QMessageBox::question(
        this,
        QStringLiteral("Удаление игры"),
        QStringLiteral("Удалить игру «%1» (ID %2)?")
            .arg(game.title)
            .arg(game.id),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    if (answer != QMessageBox::Yes) {
        return;
    }

    games.removeAt(index);
    refreshGamesList();

    ui->titleEdit->clear();
    ui->genreEdit->clear();
    ui->ratingSpin->setValue(0);
    ui->finishedCheck->setChecked(false);
    ui->titleEdit->setFocus();
}

void MainWindow::refreshGamesList(int selectedId)
{
    const QSignalBlocker blocker(ui->gamesList);
    ui->gamesList->clear();

    QListWidgetItem *itemToSelect = nullptr;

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

        if (game.id == selectedId) {
            itemToSelect = item;
        }
    }

    if (itemToSelect) {
        ui->gamesList->setCurrentItem(itemToSelect);
    }

    updateGameSelection();
}