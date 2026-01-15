#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTableWidget>
#include <QPushButton>
#include <QDate>
#include <QTime>
#include <QVector>
#include <QString>
#include <QComboBox>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

// Represents one pricing type/option
struct PricingOption
{
    QString internalName;  // e.g. "LABOR", "LABOR_MATERIALS", "FAMILY", "SPECIAL_DISCOUNT"
    QString displayName;   // e.g. "LBR", "LBR+MTRLS", "FAMILY DISCOUNT", "SPECIAL DISCOUNT"
    double  ratePerFoot;   // e.g. 3.0, 5.0, 2.0
};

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

    void managePricingTypes();   // add/delete pricing types

private:
    void setupUI();
    void setupDatabase();
    void loadCustomers();
    void updateTotalEarningsRow();

    void loadPricingOptions();   // load from PricingOptions table
    QComboBox *createPricingComboDynamic(const QString &currentInternalName);

private:
    Ui::MainWindow *ui;

    QTableWidget *table;
    QPushButton *addButton;
    QPushButton *deleteButton;
    QPushButton *managePricingButton;   // "Manage Pricing Types..."

    QVector<PricingOption> pricingOptions;   // in‑memory pricing types
};

#endif // MAINWINDOW_H
