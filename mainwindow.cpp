#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVariant>
#include <QHash>
#include <QLineEdit>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QFile>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSaveFile>
#include <QDataStream>
#include <QtEndian>

#include <cmath>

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

static constexpr qint64 maxCatalogFileSize = 2'097'152;

static bool readJsonInteger(const QJsonValue &value, int minimum,
                            int maximum, int &result)
{
    if (!value.isDouble()) {
        return false;
    }

    const double number = value.toDouble();
    if (!std::isfinite(number) || std::trunc(number) != number
        || number < minimum || number > maximum) {
        return false;
    }

    result = static_cast<int>(number);
    return true;
}

static bool readJsonCatalog(const QString &path, QList<Game> &loaded,
                            QString &error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }

    if (file.size() > maxCatalogFileSize) {
        error = QStringLiteral("Размер файла превышает 2 097 152 байта.");
        return false;
    }

    const QByteArray bytes = file.read(maxCatalogFileSize + 1);
    if (file.error() != QFileDevice::NoError) {
        error = file.errorString();
        return false;
    }

    if (bytes.size() > maxCatalogFileSize) {
        error = QStringLiteral("Размер файла превышает 2 097 152 байта.");
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        error = QStringLiteral("Некорректный JSON: %1")
                    .arg(parseError.errorString());
        return false;
    }

    if (!document.isObject()) {
        error = QStringLiteral("Корневой элемент JSON должен быть объектом.");
        return false;
    }

    const QJsonObject root = document.object();
    const QJsonValue version = root.value(QStringLiteral("schemaVersion"));
    const QJsonValue itemsValue = root.value(QStringLiteral("items"));

    if (!version.isDouble() || version.toDouble() != 1.0) {
        error = QStringLiteral("Ожидалась числовая версия schemaVersion 1.");
        return false;
    }

    if (!itemsValue.isArray()) {
        error = QStringLiteral("Поле items должно быть массивом.");
        return false;
    }

    const QJsonArray items = itemsValue.toArray();
    if (items.size() > 10'000) {
        error = QStringLiteral("В файле больше 10 000 записей.");
        return false;
    }

    QList<Game> temporary;
    temporary.reserve(items.size());
    QSet<int> usedIds;

    for (qsizetype i = 0; i < items.size(); ++i) {
        const QString prefix = QStringLiteral("Запись %1: ").arg(i + 1);
        const QJsonValue item = items.at(i);

        if (!item.isObject()) {
            error = prefix + QStringLiteral("ожидался объект.");
            return false;
        }

        const QJsonObject object = item.toObject();
        const QJsonValue title = object.value(QStringLiteral("title"));
        const QJsonValue genre = object.value(QStringLiteral("genre"));
        const QJsonValue finished = object.value(QStringLiteral("finished"));

        Game game;
        if (!readJsonInteger(object.value(QStringLiteral("id")),
                             1, 1'000'000, game.id)) {
            error = prefix + QStringLiteral("id должен быть целым от 1 до 1 000 000.");
            return false;
        }

        if (!readJsonInteger(object.value(QStringLiteral("rating")),
                             0, 10, game.rating)) {
            error = prefix + QStringLiteral("rating должен быть целым от 0 до 10.");
            return false;
        }

        if (!title.isString() || !genre.isString() || !finished.isBool()) {
            error = prefix + QStringLiteral(
                "title и genre должны быть строками, а finished — логическим значением.");
            return false;
        }

        game.title = title.toString().trimmed();
        game.genre = genre.toString().trimmed();
        game.finished = finished.toBool();

        const QString validationError = validateGame(game);
        if (!validationError.isEmpty()) {
            error = prefix + validationError;
            return false;
        }

        if (usedIds.contains(game.id)) {
            error = prefix + QStringLiteral("повторяется ID %1.").arg(game.id);
            return false;
        }

        usedIds.insert(game.id);
        temporary.append(game);
    }

    loaded.swap(temporary);
    return true;
}

static bool writeJsonCatalog(const QString &path, const QList<Game> &games,
                             QString &error)
{
    QJsonArray items;
    for (const Game &game : games) {
        items.append(QJsonObject{
            {QStringLiteral("id"), game.id},
            {QStringLiteral("title"), game.title},
            {QStringLiteral("genre"), game.genre},
            {QStringLiteral("rating"), game.rating},
            {QStringLiteral("finished"), game.finished}
        });
    }

    const QJsonDocument document(QJsonObject{
        {QStringLiteral("schemaVersion"), 1},
        {QStringLiteral("items"), items}
    });

    QByteArray bytes = document.toJson(QJsonDocument::Indented);
    if (bytes.size() > maxCatalogFileSize) {
        bytes = document.toJson(QJsonDocument::Compact);
    }

    if (bytes.size() > maxCatalogFileSize) {
        error = QStringLiteral("Каталог превышает допустимый размер JSON-файла.");
        return false;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        error = file.errorString();
        return false;
    }

    if (file.write(bytes) != bytes.size()) {
        error = file.errorString();
        file.cancelWriting();
        return false;
    }

    if (!file.commit()) {
        error = file.errorString();
        return false;
    }

    return true;
}

static constexpr quint32 binSignature = 0x51474331;
static constexpr quint16 binVersion = 1;

static void configureBinStream(QDataStream &stream)
{
    stream.setVersion(QDataStream::Qt_6_0);
    stream.setByteOrder(QDataStream::BigEndian);
}

static bool readBinString(QDataStream &stream, QString &result)
{
    QIODevice *device = stream.device();
    const QByteArray header = device->peek(sizeof(quint32));
    if (header.size() != sizeof(quint32)) {
        return false;
    }

    const quint32 byteCount = qFromBigEndian<quint32>(header.constData());
    const qint64 available = device->bytesAvailable() - sizeof(quint32);

    if (byteCount % 2 != 0 || qint64(byteCount) > available) {
        return false;
    }

    stream >> result;
    return stream.status() == QDataStream::Ok;
}

static bool readBinCatalog(const QString &path, QList<Game> &loaded,
                           QString &error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }

    if (file.size() > maxCatalogFileSize) {
        error = QStringLiteral("Размер файла превышает 2 097 152 байта.");
        return false;
    }

    const QByteArray bytes = file.read(maxCatalogFileSize + 1);
    if (file.error() != QFileDevice::NoError) {
        error = file.errorString();
        return false;
    }

    if (bytes.size() > maxCatalogFileSize) {
        error = QStringLiteral("Размер файла превышает 2 097 152 байта.");
        return false;
    }

    QDataStream stream(bytes);
    configureBinStream(stream);

    quint32 signature = 0;
    quint16 version = 0;
    quint32 count = 0;
    stream >> signature >> version >> count;

    if (stream.status() != QDataStream::Ok) {
        error = QStringLiteral("Заголовок BIN усечён.");
        return false;
    }

    if (signature != binSignature || version != binVersion) {
        error = QStringLiteral("Неверная сигнатура или версия BIN.");
        return false;
    }

    if (count > 10'000) {
        error = QStringLiteral("В файле указано больше 10 000 записей.");
        return false;
    }

    QList<Game> temporary;
    temporary.reserve(count);
    QSet<int> usedIds;

    for (quint32 i = 0; i < count; ++i) {
        const QString prefix = QStringLiteral("Запись %1: ").arg(i + 1);
        qint32 id = 0;
        qint32 rating = 0;
        quint8 finished = 0;
        Game game;

        stream >> id;
        if (stream.status() != QDataStream::Ok
            || !readBinString(stream, game.title)
            || !readBinString(stream, game.genre)) {
            error = prefix + QStringLiteral("повреждены ID или строковые поля.");
            return false;
        }

        stream >> rating >> finished;
        if (stream.status() != QDataStream::Ok) {
            error = prefix + QStringLiteral("отсутствует оценка или статус.");
            return false;
        }

        if (finished > 1) {
            error = prefix + QStringLiteral("статус должен быть равен 0 или 1.");
            return false;
        }

        game.id = id;
        game.title = game.title.trimmed();
        game.genre = game.genre.trimmed();
        game.rating = rating;
        game.finished = finished == 1;

        const QString validationError = validateGame(game);
        if (!validationError.isEmpty()) {
            error = prefix + validationError;
            return false;
        }

        if (usedIds.contains(game.id)) {
            error = prefix + QStringLiteral("повторяется ID %1.").arg(game.id);
            return false;
        }

        usedIds.insert(game.id);
        temporary.append(game);
    }

    if (!stream.atEnd()) {
        error = QStringLiteral("После последней записи в BIN есть лишние байты.");
        return false;
    }

    loaded.swap(temporary);
    return true;
}

static bool writeBinCatalog(const QString &path, const QList<Game> &games,
                            QString &error)
{
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    configureBinStream(stream);

    stream << binSignature << binVersion << quint32(games.size());

    for (const Game &game : games) {
        stream << qint32(game.id) << game.title << game.genre
               << qint32(game.rating) << game.finished;
    }

    if (stream.status() != QDataStream::Ok) {
        error = QStringLiteral("Не удалось сформировать BIN.");
        return false;
    }

    if (bytes.size() > maxCatalogFileSize) {
        error = QStringLiteral("Каталог превышает допустимый размер BIN-файла.");
        return false;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        error = file.errorString();
        return false;
    }

    if (file.write(bytes) != bytes.size()) {
        error = file.errorString();
        file.cancelWriting();
        return false;
    }

    if (!file.commit()) {
        error = file.errorString();
        return false;
    }

    return true;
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
    connect(ui->searchEdit, &QLineEdit::textChanged, this, [this] {
        const qsizetype index = selectedGameIndex();
        const int selectedId = index >= 0 ? games.at(index).id : 0;
        refreshGamesList(selectedId);
    });

    connect(ui->loadJsonButton, &QPushButton::clicked,
            this, &MainWindow::loadJson);
    connect(ui->saveJsonButton, &QPushButton::clicked,
            this, &MainWindow::saveJson);
    connect(ui->loadBinButton, &QPushButton::clicked,
            this, &MainWindow::loadBin);
    connect(ui->saveBinButton, &QPushButton::clicked,
            this, &MainWindow::saveBin);

    updateGameSelection();
    refreshStatistics();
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
    catalogModified = true;
    refreshGamesList();
    refreshStatistics();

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
    catalogModified = true;
    refreshGamesList(candidate.id);
    refreshStatistics();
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
    catalogModified = true;
    refreshGamesList();
    refreshStatistics();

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
    const QString query = ui->searchEdit->text();

    for (const Game &game : games) {
        if (!query.isEmpty() && !game.title.contains(query, Qt::CaseInsensitive)) {
            continue;
        }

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

void MainWindow::refreshStatistics()
{
    QSet<QString> categories;
    QHash<QString, int> counts;
    qint64 ratingSum = 0;

    for (const Game &game : games) {
        categories.insert(game.genre);
        ++counts[game.genre];
        ratingSum += game.rating;
    }

    QMap<QString, int> orderedCounts;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        orderedCounts.insert(it.key(), it.value());
    }

    const QString average = games.isEmpty()
        ? QStringLiteral("Нет данных")
        : QString::number(static_cast<double>(ratingSum) / games.size(), 'f', 2);

    QStringList report;
    report.append(QStringLiteral("Всего записей: %1").arg(games.size()));
    report.append(QStringLiteral("Число категорий: %1").arg(categories.size()));
    report.append(QStringLiteral("Средняя оценка: %1").arg(average));

    if (!orderedCounts.isEmpty()) {
        report.append(QString());
        report.append(QStringLiteral("Записей по категориям:"));

        for (auto it = orderedCounts.cbegin(); it != orderedCounts.cend(); ++it) {
            report.append(QStringLiteral("%1: %2").arg(it.key()).arg(it.value()));
        }
    }

    ui->resultEdit->setPlainText(report.join('\n'));
}

bool MainWindow::saveJson()
{
    QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Сохранить каталог в JSON"),
        QStringLiteral("catalog.json"), QStringLiteral("JSON (*.json)"));

    if (path.isEmpty()) {
        return false;
    }

    if (!path.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".json");
    }

    QString error;
    if (!writeJsonCatalog(path, games, error)) {
        QMessageBox::warning(this, QStringLiteral("Сохранение JSON"), error);
        return false;
    }

    catalogModified = false;
    return true;
}

void MainWindow::loadJson()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Открыть каталог из JSON"),
        QString(), QStringLiteral("JSON (*.json)"));

    if (path.isEmpty()) {
        return;
    }

    QList<Game> loaded;
    QString error;
    if (!readJsonCatalog(path, loaded, error)) {
        QMessageBox::warning(this, QStringLiteral("Открытие JSON"), error);
        return;
    }

    applyLoadedCatalog(loaded);
}

void MainWindow::applyLoadedCatalog(QList<Game> &loaded)
{
    if (!maybeSave()) {
        return;
    }

    games.swap(loaded);
    catalogModified = false;

    {
        const QSignalBlocker blocker(ui->searchEdit);
        ui->searchEdit->clear();
    }

    ui->titleEdit->clear();
    ui->genreEdit->clear();
    ui->ratingSpin->setValue(0);
    ui->finishedCheck->setChecked(false);
    refreshGamesList();
    refreshStatistics();
}

bool MainWindow::maybeSave()
{
    if (!catalogModified) {
        return true;
    }

    QMessageBox dialog(QMessageBox::Warning,
                       QStringLiteral("Несохранённые изменения"),
                       QStringLiteral("Сохранить текущий каталог?"),
                       QMessageBox::NoButton, this);

    auto *saveButton = dialog.addButton(
        QStringLiteral("Сохранить"), QMessageBox::AcceptRole);
    auto *discardButton = dialog.addButton(
        QStringLiteral("Не сохранять"), QMessageBox::DestructiveRole);
    auto *cancelButton = dialog.addButton(
        QStringLiteral("Отмена"), QMessageBox::RejectRole);

    dialog.setDefaultButton(cancelButton);
    dialog.setEscapeButton(cancelButton);
    dialog.exec();

    if (dialog.clickedButton() == saveButton) {
        return saveJson();
    }

    return dialog.clickedButton() == discardButton;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (maybeSave()) {
        event->accept();
    } else {
        event->ignore();
    }
}

void MainWindow::loadBin()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Открыть каталог из BIN"),
        QString(), QStringLiteral("BIN (*.bin)"));

    if (path.isEmpty()) {
        return;
    }

    QList<Game> loaded;
    QString error;
    if (!readBinCatalog(path, loaded, error)) {
        QMessageBox::warning(this, QStringLiteral("Открытие BIN"), error);
        return;
    }

    applyLoadedCatalog(loaded);
}

void MainWindow::saveBin()
{
    QFileDialog dialog(this, QStringLiteral("Сохранить каталог в BIN"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setNameFilter(QStringLiteral("BIN (*.bin)"));
    dialog.setDefaultSuffix(QStringLiteral("bin"));
    dialog.selectFile(QStringLiteral("catalog.bin"));

    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) {
        return;
    }

    const QString path = dialog.selectedFiles().first();
    QString error;
    if (!writeBinCatalog(path, games, error)) {
        QMessageBox::warning(this, QStringLiteral("Сохранение BIN"), error);
        return;
    }

    catalogModified = false;
}