#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QList>

#include "game.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    Ui::MainWindow *ui;
    QList<Game> games;

    void addGame();
    void editGame();
    void deleteGame();

    Game readGameFromForm(int id) const;
    qsizetype selectedGameIndex() const;
    void updateGameSelection();
    void refreshGamesList(int selectedId = 0);
    void refreshStatistics();
};
#endif // MAINWINDOW_H
