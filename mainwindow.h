#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QList>
#include <QCloseEvent>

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

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    Ui::MainWindow *ui;
    QList<Game> games;
    bool catalogModified = false;

    void addGame();
    void editGame();
    void deleteGame();

    Game readGameFromForm(int id) const;
    qsizetype selectedGameIndex() const;
    void updateGameSelection();
    void refreshGamesList(int selectedId = 0);
    void refreshStatistics();
    void loadJson();
    bool saveJson();
    void loadBin();
    void saveBin();
    void applyLoadedCatalog(QList<Game> &loaded);
    bool maybeSave();
};
#endif // MAINWINDOW_H
