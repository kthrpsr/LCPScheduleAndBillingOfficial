#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QComboBox>
#include <QDateEdit>
#include <QTimeEdit>
#include <QBrush>
#include <QColor>
#include <QFont>
#include <QPalette>
#include <QTime>
#include <QDate>
#include <Qt>
#include <QRegularExpression>   // for email validation

// Rates
const double LABOR_ONLY_RATE       = 3.0;
const double LABOR_MATERIALS_RATE  = 5.0;
const double FAMILY_DISCOUNT_RATE  = 2.0;

// ---------- helpers ----------

static double computePrice(double feet, const QString &pricingType)
{
    if (feet <= 0.0)
        return 0.0;

    if (pricingType.compare("Labor", Qt::CaseInsensitive) == 0)
        return feet * LABOR_ONLY_RATE;

    if (pricingType.compare("Family", Qt::CaseInsensitive) == 0)
        return feet * FAMILY_DISCOUNT_RATE;

    return feet * LABOR_MATERIALS_RATE;
}

static QComboBox* createPricingCombo(QWidget *parent, const QString &current)
{
    QComboBox *combo = new QComboBox(parent);
    combo->addItem("LBR ($3/ft)");
    combo->addItem("LBR+MTRLS ($5/ft)");
    combo->addItem("FAMILY DISCOUNT ($2/ft)");

    // Tooltips explaining pricing types
    combo->setItemData(0,
                       "Labor only: $3 per foot. Materials billed separately.",
                       Qt::ToolTipRole);
    combo->setItemData(1,
                       "Labor + materials: $5 per foot. Everything included.",
                       Qt::ToolTipRole);
    combo->setItemData(2,
                       "Family discount: $2 per foot (special rate).",
                       Qt::ToolTipRole);

    if (current.compare("Labor", Qt::CaseInsensitive) == 0 ||
        current.startsWith("LBR ($3"))
        combo->setCurrentIndex(0);
    else if (current.compare("Family", Qt::CaseInsensitive) == 0 ||
             current.startsWith("FAMILY DISCOUNT"))
        combo->setCurrentIndex(2);
    else
        combo->setCurrentIndex(1);

    return combo;
}

static QDateEdit* createDateEdit(QWidget *parent, const QString &dateStr)
{
    QDateEdit *edit = new QDateEdit(parent);
    edit->setCalendarPopup(true);
    edit->setDisplayFormat("MM/dd/yyyy");

    // Tooltip: how to change month/day/year
    edit->setToolTip(
        "Click on month, day, or year to select the part you want,\n"
        "then use the up/down arrows or mouse wheel to change it.\n"
        "You can also open the calendar and pick a date.");

    if (!dateStr.isEmpty()) {
        QDate d = QDate::fromString(dateStr, Qt::ISODate);
        edit->setDate(d.isValid() ? d : QDate::currentDate());
    } else {
        edit->setDate(QDate::currentDate());
    }
    return edit;
}

static QTimeEdit* createSingleTimeEdit(QWidget *parent, const QString &timeStr)
{
    QTimeEdit *edit = new QTimeEdit(parent);
    edit->setDisplayFormat("hh:mm AP");      // 12 hour with AM/PM

    // Tooltip: how to change hour/minute and AM/PM
    edit->setToolTip(
        "Click on hour, minute, or AM/PM to select it,\n"
        "then use the up/down arrows or mouse wheel to adjust.\n"
        "Click on AM/PM to toggle between AM and PM.");

    if (!timeStr.isEmpty()) {
        QTime t = QTime::fromString(timeStr, "hh:mm:ss");
        if (!t.isValid())
            t = QTime::fromString(timeStr, "hh:mm");
        edit->setTime(t.isValid() ? t : QTime(8, 0));
    } else {
        edit->setTime(QTime(8, 0));
    }
    return edit;
}

static void styleStatusComboCurrent(QComboBox *combo, const QString &status)
{
    if (!combo)
        return;

    QString upper = status.toUpper();
    if (upper != "COMPLETE")
        upper = "PENDING";

    int index = (upper == "PENDING") ? 0 : 1;
    combo->setCurrentIndex(index);

    QFont f = combo->font();
    f.setBold(true);
    combo->setFont(f);

    QPalette pal = combo->palette();
    QColor c = (upper == "PENDING") ? QColor("gray") : QColor("green");
    pal.setColor(QPalette::Text, c);
    pal.setColor(QPalette::ButtonText, c);
    combo->setPalette(pal);
}

static QComboBox* createStatusCombo(QWidget *parent, const QString &status)
{
    QComboBox *combo = new QComboBox(parent);
    combo->addItem("PENDING");
    combo->addItem("COMPLETE");

    combo->setItemData(0, QColor("gray"),  Qt::ForegroundRole);
    combo->setItemData(1, QColor("green"), Qt::ForegroundRole);

    styleStatusComboCurrent(combo, status);
    return combo;
}

// Composite widget with two QTimeEdit controls
static QWidget* createTimeRangeWidget(QWidget *parent,
                                      const QString &startStr,
                                      const QString &endStr,
                                      int row,
                                      MainWindow *mw)
{
    QWidget *container = new QWidget(parent);
    QHBoxLayout *layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);

    QTimeEdit *startEdit = createSingleTimeEdit(container, startStr);
    QTimeEdit *endEdit   = createSingleTimeEdit(container, endStr);

    QLabel *dash = new QLabel("-", container);
    dash->setAlignment(Qt::AlignCenter);

    layout->addWidget(startEdit);
    layout->addWidget(dash);
    layout->addWidget(endEdit);

    QObject::connect(startEdit, &QTimeEdit::timeChanged, mw,
                     [mw, row](const QTime &t) { mw->handleStartTimeChanged(row, t); });
    QObject::connect(endEdit,  &QTimeEdit::timeChanged, mw,
                     [mw, row](const QTime &t) { mw->handleEndTimeChanged(row, t); });

    container->setLayout(layout);
    return container;
}

// ---------- MainWindow ----------

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , addButton(nullptr)
    , deleteButton(nullptr)
    , table(nullptr)
{
    ui->setupUi(this);

    setupDatabase();
    setupUI();
    loadCustomers();

    connect(addButton,    &QPushButton::clicked, this, &MainWindow::addCustomer);
    connect(deleteButton, &QPushButton::clicked, this, &MainWindow::deleteCustomer);
    connect(table,        &QTableWidget::itemChanged, this, &MainWindow::handleItemChanged);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupUI()
{
    QLabel *label = new QLabel("LAWNCAREPROS HOLIDAY LIGHTING SCHEDULE & BILLING", this);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet("font-size: 22px; font-weight: bold;");

    addButton = new QPushButton("Add Customer", this);
    addButton->setStyleSheet(
        "background-color: #4CAF50; "
        "color: white; "
        "font-size: 16px; "
        "padding: 10px;"
        );

    deleteButton = new QPushButton("Delete Selected", this);
    deleteButton->setStyleSheet(
        "background-color: #f44336; "
        "color: white; "
        "font-size: 16px; "
        "padding: 10px;"
        );

    table = new QTableWidget(0, 12, this);
    QStringList headers;
    headers << "ID" << "Address" << "Name" << "Email"
            << "Phone" << "Feet" << "Pricing Type" << "Total"
            << "Payment Status" << "Date" << "Time" << "Comments";
    table->setHorizontalHeaderLabels(headers);

    // Header tooltips for pricing and total
    if (QTableWidgetItem *pricingHeader = table->horizontalHeaderItem(6)) {
        pricingHeader->setToolTip(
            "Choose how this job is priced:\n"
            "• LBR ($3/ft) – labor only\n"
            "• LBR+MTRLS ($5/ft) – labor + materials\n"
            "• FAMILY DISCOUNT ($2/ft) – discounted rate.");
    }
    if (QTableWidgetItem *totalHeader = table->horizontalHeaderItem(7)) {
        totalHeader->setToolTip(
            "Total price for this job, based on feet and pricing type.");
    }

    QFont headerFont = table->horizontalHeader()->font();
    headerFont.setBold(true);
    table->horizontalHeader()->setFont(headerFont);

    table->horizontalHeader()->setStretchLastSection(false);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::DoubleClicked
                           | QAbstractItemView::SelectedClicked);

    table->setColumnHidden(0, true);

    QHBoxLayout *titleLayout = new QHBoxLayout;
    titleLayout->addStretch();
    titleLayout->addWidget(label);
    titleLayout->addStretch();

    QHBoxLayout *buttonRow = new QHBoxLayout;
    buttonRow->addWidget(addButton);
    buttonRow->addWidget(deleteButton);

    QWidget *central = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout;
    layout->addLayout(titleLayout);
    layout->addLayout(buttonRow);
    layout->addWidget(table);
    central->setLayout(layout);
    setCentralWidget(central);

    resize(1200, 650);
}

void MainWindow::setupDatabase()
{
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName("lights.db");

    if (!db.open()) {
        QMessageBox::critical(this, "Database Error", db.lastError().text());
        return;
    }

    QSqlQuery query;
    if (!query.exec(
            "CREATE TABLE IF NOT EXISTS Customers ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "name TEXT, "
            "email TEXT UNIQUE, "
            "phone TEXT, "
            "address TEXT, "
            "feet REAL, "
            "price REAL, "
            "pricingType TEXT, "
            "status TEXT, "
            "date TEXT, "
            "startTime TEXT, "
            "endTime TEXT, "
            "comments TEXT)")) {
        qWarning() << "Create table failed:" << query.lastError().text();
    }

    if (!query.exec(
            "INSERT OR IGNORE INTO Customers (name, email, phone, address, "
            "feet, price, pricingType, status, date, startTime, endTime, comments) VALUES "
            "('John Doe', 'john@example.com', '', '', NULL, NULL, 'Labor+Materials', 'PENDING', '', '', '', ''), "
            "('Jane Smith', 'jane@example.com', '', '', NULL, NULL, 'Labor', 'PENDING', '', '', '', '')")) {
        qWarning() << "Seed data failed:" << query.lastError().text();
    }
}

void MainWindow::loadCustomers()
{
    table->blockSignals(true);

    // Remove all existing rows (including old footer if present)
    table->setRowCount(0);

    QSqlQuery query(
        "SELECT id, address, name, email, phone, feet, price, "
        "pricingType, status, date, startTime, endTime, comments "
        "FROM Customers"
        );
    int row = 0;
    while (query.next()) {
        table->insertRow(row);

        table->setItem(row, 0, new QTableWidgetItem(query.value(0).toString()));
        table->setItem(row, 1, new QTableWidgetItem(query.value(1).toString()));
        table->setItem(row, 2, new QTableWidgetItem(query.value(2).toString()));
        table->setItem(row, 3, new QTableWidgetItem(query.value(3).toString()));
        table->setItem(row, 4, new QTableWidgetItem(query.value(4).toString()));

        QString feetText = query.value(5).isNull()
                               ? QString()
                               : QString::number(query.value(5).toDouble());
        QTableWidgetItem *feetItem = new QTableWidgetItem(feetText);
        table->setItem(row, 5, feetItem);

        QString pricingType = query.value(7).toString();
        QComboBox *pricingCombo = createPricingCombo(table, pricingType);
        table->setCellWidget(row, 6, pricingCombo);

        int pricingRow = row;
        connect(pricingCombo, &QComboBox::currentTextChanged, this,
                [this, pricingRow](const QString &) {
                    QTableWidgetItem *feetItem = table->item(pricingRow, 5);
                    if (!feetItem) {
                        feetItem = new QTableWidgetItem;
                        table->setItem(pricingRow, 5, feetItem);
                    }
                    handleItemChanged(feetItem);
                });

        double price = query.value(6).toDouble();
        QString totalText = query.value(6).isNull()
                                ? "$0.00"
                                : QString("$%1").arg(price, 0, 'f', 2);
        QTableWidgetItem *totalItem = new QTableWidgetItem(totalText);
        totalItem->setFlags(totalItem->flags() & ~Qt::ItemIsEditable);
        table->setItem(row, 7, totalItem);

        QString statusStr = query.value(8).toString();
        if (statusStr.isEmpty())
            statusStr = "PENDING";
        QComboBox *statusCombo = createStatusCombo(table, statusStr);
        table->setCellWidget(row, 8, statusCombo);

        int currentRow = row;
        connect(statusCombo, &QComboBox::currentTextChanged, this,
                [this, currentRow](const QString &text) {
                    QTableWidgetItem *idItem = table->item(currentRow, 0);
                    if (!idItem)
                        return;
                    bool ok = false;
                    int id = idItem->text().toInt(&ok);
                    if (!ok)
                        return;

                    QString status = text.toUpper();
                    if (status != "COMPLETE")
                        status = "PENDING";

                    if (QComboBox *combo =
                        qobject_cast<QComboBox*>(table->cellWidget(currentRow, 8))) {
                        styleStatusComboCurrent(combo, status);
                    }

                    QSqlQuery q;
                    q.prepare("UPDATE Customers SET status = :status WHERE id = :id");
                    q.bindValue(":status", status);
                    q.bindValue(":id", id);
                    if (!q.exec()) {
                        QMessageBox::warning(nullptr, "Update Failed",
                                             "Could not update payment status: " + q.lastError().text());
                    }

                    updateTotalEarningsRow();
                });

        QString dateStr = query.value(9).toString();
        QDateEdit *dateEdit = createDateEdit(table, dateStr);
        table->setCellWidget(row, 9, dateEdit);

        int dateRow = row;
        connect(dateEdit, &QDateEdit::dateChanged, this,
                [this, dateRow](const QDate &d) {
                    handleDateChanged(dateRow, d);
                });

        QString startStr = query.value(10).toString();
        QString endStr   = query.value(11).toString();
        QWidget *timeRange = createTimeRangeWidget(table, startStr, endStr, row, this);
        table->setCellWidget(row, 10, timeRange);

        QTableWidgetItem *commentsItem = new QTableWidgetItem(query.value(12).toString());
        table->setItem(row, 11, commentsItem);

        ++row;
    }

    QHeaderView *header = table->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Stretch);
    header->resizeSection(11, 200);

    // Now append exactly one NET REVENUE footer row
    updateTotalEarningsRow();

    table->blockSignals(false);
}

void MainWindow::updateTotalEarningsRow()
{
    if (!table)
        return;

    // First remove any previous spans (from old footer)
    table->clearSpans();

    // Remove any existing footer row if present.
    // Footer row is always the last row and has empty ID (column 0).
    int rowCount = table->rowCount();
    if (rowCount > 0) {
        QTableWidgetItem *lastIdItem = table->item(rowCount - 1, 0);
        if (lastIdItem && lastIdItem->text().isEmpty()) {
            table->removeRow(rowCount - 1);
            rowCount = table->rowCount();
        }
    }

    // Compute total from DB
    double total = 0.0;
    QSqlQuery q("SELECT price FROM Customers WHERE price IS NOT NULL AND status = 'COMPLETE'");
    while (q.next())
        total += q.value(0).toDouble();

    QString fullText = QString("NET REVENUE: $%1").arg(total, 0, 'f', 2);

    // Status bar hint: NET REVENUE only counts COMPLETE jobs
    statusBar()->showMessage(
        "NET REVENUE only includes jobs marked COMPLETE.", 5000);

    // Insert footer as the last row
    int footerRow = table->rowCount();
    table->insertRow(footerRow);

    // ID cell blank to mark footer
    QTableWidgetItem *idFooter = new QTableWidgetItem;
    idFooter->setText(QString());
    table->setItem(footerRow, 0, idFooter);

    // Text in Address column (column 1), spanning across visible columns
    QTableWidgetItem *footerItem = new QTableWidgetItem(fullText);
    table->setItem(footerRow, 1, footerItem);

    QFont baseFont = table->font();
    baseFont.setBold(true);
    baseFont.setPointSize(baseFont.pointSize() + 2);

    footerItem->setFont(baseFont);
    footerItem->setForeground(QBrush(QColor("green")));
    footerItem->setTextAlignment(Qt::AlignCenter);

    int firstVisibleCol = 1;
    int colCount = table->columnCount();
    int spanCols = colCount - firstVisibleCol;
    table->setSpan(footerRow, firstVisibleCol, 1, spanCols);

    // Make footer row read‑only and centered
    for (int c = 0; c < colCount; ++c) {
        QTableWidgetItem *it = table->item(footerRow, c);
        if (!it)
            continue;
        it->setFlags(it->flags() & ~Qt::ItemIsEditable);
        it->setTextAlignment(Qt::AlignCenter);
    }
}

void MainWindow::addCustomer()
{
    QSqlQuery query;
    if (!query.exec(
            "INSERT INTO Customers (name, email, phone, address, feet, price, "
            "pricingType, status, date, startTime, endTime, comments) "
            "VALUES ('', '', '', '', NULL, NULL, 'Labor+Materials', 'PENDING', '', '', '', '')")) {
        QMessageBox::warning(this, "Error", query.lastError().text());
        return;
    }

    loadCustomers();
    QMessageBox::information(this, "New Customer",
                             "Blank customer created. Fill in the fields directly in the table.");
}

void MainWindow::deleteCustomer()
{
    int row = table->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Delete Customer",
                                 "Please select a customer row to delete.");
        return;
    }

    // Prevent deleting footer row (it has empty ID)
    QTableWidgetItem *idItem = table->item(row, 0);
    if (!idItem || idItem->text().isEmpty()) {
        QMessageBox::information(this, "Delete Customer",
                                 "Cannot delete the NET REVENUE row.");
        return;
    }

    bool ok = false;
    int id = idItem->text().toInt(&ok);
    if (!ok) {
        QMessageBox::warning(this, "Delete Customer",
                             "Invalid customer ID.");
        return;
    }

    auto reply = QMessageBox::question(
        this,
        "Delete Customer",
        "Are you sure you want to delete this customer?",
        QMessageBox::Yes | QMessageBox::No
        );

    if (reply != QMessageBox::Yes)
        return;

    QSqlQuery query;
    query.prepare("DELETE FROM Customers WHERE id = :id");
    query.bindValue(":id", id);

    if (!query.exec()) {
        QMessageBox::warning(this, "Delete Customer",
                             "Failed to delete customer: " + query.lastError().text());
        return;
    }

    loadCustomers();
}

void MainWindow::handleStartTimeChanged(int row, const QTime &time)
{
    QTableWidgetItem *idItem = table->item(row, 0);
    if (!idItem || idItem->text().isEmpty())
        return; // ignore footer row

    bool ok = false;
    int id = idItem->text().toInt(&ok);
    if (!ok)
        return;

    // Validation: end time must not be before start time
    QWidget *timeRange = table->cellWidget(row, 10);
    if (timeRange) {
        auto layout = qobject_cast<QHBoxLayout *>(timeRange->layout());
        if (layout && layout->count() >= 3) {
            QTimeEdit *startEdit = qobject_cast<QTimeEdit *>(layout->itemAt(0)->widget());
            QTimeEdit *endEdit   = qobject_cast<QTimeEdit *>(layout->itemAt(2)->widget());
            if (startEdit && endEdit) {
                QTime endTime = endEdit->time();
                if (endTime.isValid() && endTime < time) {
                    QMessageBox::warning(this, "Invalid Time",
                                         "Start time cannot be after end time.");
                    // Just revert startEdit to previous value from DB
                    QSqlQuery q;
                    q.prepare("SELECT startTime FROM Customers WHERE id = :id");
                    q.bindValue(":id", id);
                    if (q.exec() && q.next()) {
                        QTime prev = QTime::fromString(q.value(0).toString(), "hh:mm:ss");
                        table->blockSignals(true);
                        startEdit->setTime(prev.isValid() ? prev : QTime(8, 0));
                        table->blockSignals(false);
                    }
                    return;
                }
            }
        }
    }

    QString timeStr = time.toString("hh:mm:ss");
    QSqlQuery query;
    query.prepare("UPDATE Customers SET startTime = :t WHERE id = :id");
    query.bindValue(":t", timeStr);
    query.bindValue(":id", id);
    if (!query.exec()) {
        QMessageBox::warning(this, "Update Failed",
                             "Could not update start time: " + query.lastError().text());
    }
}

void MainWindow::handleEndTimeChanged(int row, const QTime &time)
{
    QTableWidgetItem *idItem = table->item(row, 0);
    if (!idItem || idItem->text().isEmpty())
        return; // ignore footer row

    bool ok = false;
    int id = idItem->text().toInt(&ok);
    if (!ok)
        return;

    // Validation: end time must not be before start time
    QWidget *timeRange = table->cellWidget(row, 10);
    if (timeRange) {
        auto layout = qobject_cast<QHBoxLayout *>(timeRange->layout());
        if (layout && layout->count() >= 3) {
            QTimeEdit *startEdit = qobject_cast<QTimeEdit *>(layout->itemAt(0)->widget());
            QTimeEdit *endEdit   = qobject_cast<QTimeEdit *>(layout->itemAt(2)->widget());
            if (startEdit && endEdit) {
                QTime startTime = startEdit->time();
                if (startTime.isValid() && time < startTime) {
                    QMessageBox::warning(this, "Invalid Time",
                                         "End time cannot be before start time.");
                    // Revert endEdit to previous value from DB
                    QSqlQuery q;
                    q.prepare("SELECT endTime FROM Customers WHERE id = :id");
                    q.bindValue(":id", id);
                    if (q.exec() && q.next()) {
                        QTime prev = QTime::fromString(q.value(0).toString(), "hh:mm:ss");
                        table->blockSignals(true);
                        endEdit->setTime(prev.isValid() ? prev : QTime(8, 0));
                        table->blockSignals(false);
                    }
                    return;
                }
            }
        }
    }

    QString timeStr = time.toString("hh:mm:ss");
    QSqlQuery query;
    query.prepare("UPDATE Customers SET endTime = :t WHERE id = :id");
    query.bindValue(":t", timeStr);
    query.bindValue(":id", id);
    if (!query.exec()) {
        QMessageBox::warning(this, "Update Failed",
                             "Could not update end time: " + query.lastError().text());
    }
}

void MainWindow::handleDateChanged(int row, const QDate &date)
{
    QTableWidgetItem *idItem = table->item(row, 0);
    if (!idItem || idItem->text().isEmpty())
        return; // ignore footer row

    bool ok = false;
    int id = idItem->text().toInt(&ok);
    if (!ok)
        return;

    QString dateStr = date.toString(Qt::ISODate);

    QSqlQuery query;
    query.prepare("UPDATE Customers SET date = :d WHERE id = :id");
    query.bindValue(":d", dateStr);
    query.bindValue(":id", id);
    if (!query.exec()) {
        QMessageBox::warning(this, "Update Failed",
                             "Could not update date: " + query.lastError().text());
    }
}

void MainWindow::handleItemChanged(QTableWidgetItem *item)
{
    if (!item)
        return;

    int col = item->column();
    int row = item->row();

    // Ignore footer row (empty ID)
    QTableWidgetItem *idItem = table->item(row, 0);
    if (!idItem || idItem->text().isEmpty())
        return;

    if (col == 0 || col == 7 || col == 8)
        return;

    bool ok = false;
    int id = idItem->text().toInt(&ok);
    if (!ok)
        return;

    QString newValue = item->text();

    QString columnName;
    switch (col) {
    case 1: columnName = "address";   break;
    case 2: columnName = "name";      break;
    case 3: columnName = "email";     break;
    case 4: columnName = "phone";     break;
    case 5: columnName = "feet";      break;
    case 11: columnName = "comments"; break;
    default:
        return;
    }

    QSqlQuery query;

    // ---- Email validation ----
    if (col == 3) {
        if (!newValue.isEmpty()) {
            QRegularExpression re(R"((\S+@\S+\.\S+))");
            if (!re.match(newValue).hasMatch()) {
                QMessageBox::warning(this, "Invalid Email",
                                     "Please enter a valid email address.");
                // Revert to DB value
                QSqlQuery q;
                q.prepare("SELECT email FROM Customers WHERE id = :id");
                q.bindValue(":id", id);
                if (q.exec() && q.next()) {
                    table->blockSignals(true);
                    item->setText(q.value(0).toString());
                    table->blockSignals(false);
                }
                return;
            }
        }
    }

    if (col == 5) {
        double feet = 0.0;
        bool feetOk = false;
        if (!item->text().isEmpty())
            feet = item->text().toDouble(&feetOk);

        // Validation: number and non‑negative
        if (!feetOk || feet < 0) {
            QMessageBox::warning(this, "Invalid Feet",
                                 "Please enter a non‑negative number for feet.");
            // Revert to DB value
            QSqlQuery q;
            q.prepare("SELECT feet FROM Customers WHERE id = :id");
            q.bindValue(":id", id);
            if (q.exec() && q.next()) {
                table->blockSignals(true);
                if (q.value(0).isNull())
                    item->setText(QString());
                else
                    item->setText(QString::number(q.value(0).toDouble()));
                table->blockSignals(false);
            }
            return;
        }

        QString comboText = "LBR+MTRLS ($5/ft)";
        if (QWidget *w = table->cellWidget(row, 6)) {
            if (QComboBox *combo = qobject_cast<QComboBox*>(w))
                comboText = combo->currentText();
        }

        QString pricingTypeForDb;
        if (comboText.startsWith("LBR ($3"))
            pricingTypeForDb = "Labor";
        else if (comboText.startsWith("FAMILY DISCOUNT"))
            pricingTypeForDb = "Family";
        else
            pricingTypeForDb = "Labor+Materials";

        if (feet <= 0) {
            table->blockSignals(true);
            QTableWidgetItem *totalItem = table->item(row, 7);
            if (totalItem)
                totalItem->setText("$0.00");
            table->blockSignals(false);

            query.prepare("UPDATE Customers "
                          "SET feet = NULL, price = NULL, pricingType = :ptype "
                          "WHERE id = :id");
            query.bindValue(":ptype", pricingTypeForDb);
            query.bindValue(":id", id);
        } else {
            double price = computePrice(feet, pricingTypeForDb);

            table->blockSignals(true);
            QTableWidgetItem *totalItem = table->item(row, 7);
            if (totalItem)
                totalItem->setText(QString("$%1").arg(price, 0, 'f', 2));
            table->blockSignals(false);

            query.prepare("UPDATE Customers "
                          "SET feet = :feet, price = :price, pricingType = :ptype "
                          "WHERE id = :id");
            query.bindValue(":feet", feet);
            query.bindValue(":price", price);
            query.bindValue(":ptype", pricingTypeForDb);
            query.bindValue(":id", id);
        }
    } else {
        query.prepare(QString("UPDATE Customers SET %1 = :value WHERE id = :id")
                          .arg(columnName));
        query.bindValue(":value", newValue);
        query.bindValue(":id", id);
    }

    if (!query.exec()) {
        QMessageBox::warning(this, "Update Failed",
                             "Could not update customer: " + query.lastError().text());
        loadCustomers();
    } else {
        // Rebuild footer row with new total
        updateTotalEarningsRow();
    }
}
