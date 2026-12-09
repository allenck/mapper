#ifndef STREETLINEEDIT_H
#define STREETLINEEDIT_H

#include <QLineEdit>
#include <QCompleter>
#include <QKeyEvent>
#include <QStringListModel>
#include <QApplication>

class StreetLineEdit : public QLineEdit {
    Q_OBJECT
public:
    explicit StreetLineEdit(QWidget *parent = nullptr);
    void configure();

private:
    QStringList abbrevList;

protected:
    void keyPressEvent(QKeyEvent *e) override;
};


#endif // STREETLINEEDIT_H
