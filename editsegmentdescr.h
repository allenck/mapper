#ifndef EDITSEGMENTDESCR_H
#define EDITSEGMENTDESCR_H

#include <QLineEdit>
#include <QObject>
#include <functional>
#include <qcompleter.h>
#include <QListWidget>

class EditSegmentDescr;
class ListWidget : public QListWidget
{
    Q_OBJECT
public:
    ListWidget(QString prefix, QWidget *parent =0);
    ~ListWidget(){}
private:
    QString _prefix;
    EditSegmentDescr* myParent;
private slots:
    void onitemClicked(QListWidgetItem* item);

};

class QListWidget;
class SegmentInfo;
class SQL;
class SegmentDescription;
class EditSegmentDescr : public QLineEdit
{
    Q_OBJECT
public:
    explicit EditSegmentDescr(QWidget *parent =nullptr);
    void setText(QString txt);
    void setSegmentId(int segmentId);
    bool isValidFormat();
    QString replaceAbbreviations(QString txt);
    QString streetName();
    SegmentDescription* segmentDescription(){return sd;}
    void setContextMenu(QList<QAction*> list);
    void configure();
    void clear();

private:
    QColor defaultBgColor;
    SegmentDescription* segdscr = nullptr;
    bool bTextEdited;
    SQL* sql = nullptr;
    int m_segmentId;
    SegmentDescription* sd = nullptr;
    QList<QAction*> addMenu;
    QStringList abbrevList;
    void keyPressEvent(QKeyEvent *e) override;
    int currField = 0;
    QListWidget* listWidget = nullptr;
    void focusInEvent(QFocusEvent *e) override;
    void completeEntry();
    QString _prefix;
    int _pos = -1;

public slots:
    void on_editingFinished();
    //void on_contextMenuEvent(const QPoint& pt);

signals:
    void descrUpdated(QString descr, QString street);

protected:
    std::function<void (const QPoint&)> func;
    //virtual void contextMenuEvent(QContextMenuEvent *event) override;
};

#endif // EDITSEGMENTDESCR_H
