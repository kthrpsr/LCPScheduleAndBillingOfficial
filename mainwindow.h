#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTableWidget>
#include <QPushButton>
#include <QDate>
#include <QTime>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void handleStartTimeChanged(int row, const QTime &time);
    void handleEndTimeChanged(int row, const QTime &time);

private slots:
    void addCustomer();
    void deleteCustomer();
    void handleItemChanged(QTableWidgetItem *item);
    void handleDateChanged(int row, const QDate &date);

private:
    void setupUI();
    void setupDatabase();
    void loadCustomers();
    void updateTotalEarningsRow();

    Ui::MainWindow *ui;

    QTableWidget *table;
    QPushButton *addButton;
    QPushButton *deleteButton;
};

#endif // MAINWINDOW_H
