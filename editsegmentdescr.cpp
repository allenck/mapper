#include "editsegmentdescr.h"
#include "segmentdescription.h"
#include "clipboard.h"
#include "sql.h"
#include <QContextMenuEvent>
//#include <functional>
#include <QMenu>
#include <qcompleter.h>
#include <qlistwidget.h>
#include <qtextedit.h>
#include "segmentselectionwidget.h"

EditSegmentDescr::EditSegmentDescr(QWidget *parent) : QLineEdit(parent) {

    QPalette pal = this->palette();
    defaultBgColor = pal.color(backgroundRole());
    //defaultBgColor = QColor(Qt::white);
    //sql = SQL::instance();
    connect(this, &QLineEdit::textEdited,[=]{
        bTextEdited = true;
    } );
    //sd = new SegmentDescription();
    connect(this, &QLineEdit::textChanged, [=]{
        bTextEdited = true;
    } );
    //connect(this, SIGNAL(editingFinished()), this, SLOT(on_editingFinished()));
    connect(this, &QLineEdit::editingFinished, [=]{
        on_editingFinished();
    });
    setContextMenuPolicy(Qt::CustomContextMenu);
    Clipboard::instance()->setContextMenu(this);
    //this->func = Clipboard::instance()->getContextMenu(this);
    //connect(this, SIGNAL(customContextMenuRequested(QPoint)), this, SLOT(on_contextMenuEvent(QPoint)));
    connect(this, &QLineEdit::customContextMenuRequested, [=](const QPoint pos){
        QMenu* menu = this->createStandardContextMenu();
        if(Clipboard::instance()->historyCount()>1)
        {
            menu->addMenu(Clipboard::instance()->getHistoryMenu());
        }
        if(!addMenu.isEmpty())
        {
            menu->addSeparator();
            foreach(QAction* act , addMenu)
                menu->addAction(act);
        }
        menu->exec(QCursor::pos());
    });
    // Parameters parms;
    // if(Configuration::instance()->currConnection)
    // {
    //     if(SQL::instance()->getParameters(&parms, Configuration::instance()->currConnection->servertype()))
    //     {
    //         abbrevList = parms.abbrevList();
    //     }
    //     setCompleter(new QCompleter(*SegmentSelectionWidget::streets()+abbrevList,this));
    //     connect(this, &QLineEdit::textChanged, this, [this](const QString &text) {
    //         QRegularExpression regex(QRegularExpression::escape("a, b - c"));
    //         QRegularExpressionMatch match = regex.match(text);
    //         if (match.hasMatch()) {
    //             // Split into parts
    //             QStringList parts = text.split(QRegularExpression("[,\\s-]+"));
    //             // Here you could update each QLineEdit's completer
    //             // For demo, just show parts in a debug text edit
    //             QTextEdit *debug = new QTextEdit(this);
    //             debug->setPlainText("Parts: " + parts.join(", "));
    //             debug->show();
    //         }
    //     });
    // }
}

void EditSegmentDescr::setText(QString txt)
{

    sd = new SegmentDescription(txt);
    if(!sd->isValidFormat(txt))
        QLineEdit::setStyleSheet(" background-color: #FFC0CB; ");
    else if(txt.contains(" to ") || txt.contains(" zur ") || sd->hasAbbreviations(txt))
        QLineEdit::setStyleSheet(" background-color: #FFFF00; ");
    else
        // QLineEdit::setStyleSheet(QString("background-color: rgb(%1, %2, %3); ")
        //                                   .arg(defaultBgColor.red()).arg(defaultBgColor.green()).arg(defaultBgColor.blue()));
        QLineEdit::setStyleSheet(QString());
    QLineEdit::setText(txt);
}

void EditSegmentDescr::setSegmentId(int segmentId)
{
    m_segmentId = segmentId;
}

void EditSegmentDescr::on_editingFinished()
{
    if (bTextEdited)
    {
        QString descr = text();
        if(!sd)
            sd = new SegmentDescription(descr);
        auto placeholder = " background-color: #FFFF00; ";
        if (!sd->isValidFormat(descr))
            QLineEdit::setStyleSheet(" background-color: #FFC0CB; ");
        else if(descr.contains(" to ") || descr.contains(" zur ") || sd->hasAbbreviations(descr))
            QLineEdit::setStyleSheet(placeholder);
        else
            QLineEdit::setStyleSheet(QString(" background-color: rgb(%1, %2, %3); ")
                                              .arg(defaultBgColor.red()).arg(defaultBgColor.green()).arg(defaultBgColor.blue()));
        setText(sd->replaceAbbreviations(descr));
        bTextEdited = false;
        emit descrUpdated(descr, sd->street());
    }
}

//****************************************** helper functions ***********
bool EditSegmentDescr::isValidFormat() {
    return sd->isValidFormat(text());
}

QString EditSegmentDescr::replaceAbbreviations(QString txt)
{
    return sd->replaceAbbreviations(txt);
}

QString EditSegmentDescr::streetName()
{
    if(sd)
        return sd->street();
    else
        return "";
}

void EditSegmentDescr::setContextMenu(QList<QAction*> list)
{
    this->addMenu = list;
}

void EditSegmentDescr::keyPressEvent(QKeyEvent *e)  {
     if(e->key() == Qt::Key_Comma || e->key() == Qt::Key_Underscore)
     {
         currField =1;
         QLineEdit::keyPressEvent(e);

         completeEntry(); // setup for entry with completer for 1st street
         return;
    }
    QLineEdit::keyPressEvent(e);
}

void EditSegmentDescr::configure()
{
    if(abbrevList.isEmpty() || completer()==nullptr)
    {
        Parameters parms;
        if(SQL::instance()->getParameters(&parms, Configuration::instance()->currConnection->servertype()))
        {
            abbrevList = parms.abbrevList();
        }
        setEchoMode(QLineEdit::Normal);
        QCompleter* completerA;
        setCompleter(completerA =new QCompleter(*SegmentSelectionWidget::streets()+abbrevList,this));
        connect(completerA, qOverload<const QString &>(&QCompleter::activated),
                this, [this](const QString &text) {
            /* handle activated */
            qApp->processEvents();
            if(this->text().contains(","))
            {
                completeEntry();
            }
        });
    }
}

void EditSegmentDescr::completeEntry()
{
    _pos = this->cursorPosition();
    listWidget = nullptr;
    QString currPrefix = completer()->completionPrefix();
    completer()->setCompletionPrefix("");
    connect(this, &QLineEdit::textChanged, this, [=](QString txt){
        // QAbstractItemModel* model = this->completer()->model();
        // QAbstractItemModel* cModel = this->completer()->completionModel();
        // QListView* view = qobject_cast<QListView*>(completer()->popup());
        // QCompleter::CompletionMode mode = completer()->completionMode();
        int newPos = this->cursorPosition();
        int startPos = -1;
        QChar nc = txt.at(newPos-1);
        if(nc == ' ')
            {
            _prefix.clear();
            startPos = -1;
        }
        else
        {
            _prefix.append(nc);
            if(startPos == -1)
                startPos = newPos;
        }
        QStringList matches;
        if(_prefix.length() > 1)
        {
            completer()->setCompletionPrefix(_prefix);
            // listWidget = new QListWidget(this);
            // QPoint globalPos = listWidget->mapToGlobal(QPoint(0,0));
            // globalPos.setY(globalPos.y()+ this->height());
            // listWidget->move(globalPos);
            // listWidget->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
            // listWidget->setWindowModality(Qt::NonModal);
            // for (int i = 0; completer()->setCurrentRow(i); i++)
            // {
            //     //qDebug() << completer()->currentCompletion() << " is match number " << i;
            //     matches.append(completer()->currentCompletion());
            //     listWidget->addItem(completer()->currentCompletion());
            // }
            // int cc = completer()->completionCount();
            // qDebug() << "completion count: " << cc;
            // if(cc > 0)
            // {
            //     listWidget->show();
            //     connect(listWidget, &QListWidget::itemClicked,this, [=](QListWidgetItem* item){
            //         QString text = this->text();
            //         //QString ccStr = completer()->completionPrefix();
            //         text.remove(_prefix);
            //         text.append(item->text());
            //         this->setText(text);
            //         completer()->setCompletionPrefix("");
            //         if(listWidget)
            //         {
            //             listWidget->hide();
            //             listWidget = nullptr;
            //         }
            //     });
            // }
            // else
            //     listWidget->hide();
            listWidget = new ListWidget(_prefix, this);
            if(completer()->completionCount()>0)
                listWidget->show();
        }
    });
}

void EditSegmentDescr::clear()
{
    configure();
}

void EditSegmentDescr::focusInEvent(QFocusEvent *e){
    QLineEdit::focusInEvent(e);
    //emit focussed(true);
    if(!completer())
        configure();
    if(listWidget)
        listWidget->hide();
}

ListWidget::ListWidget(QString prefix,QWidget* parent )
    : QListWidget{parent}
{
    _prefix = prefix;
    QPoint globalPos = mapToGlobal(QPoint(0,0));
    globalPos.setY(globalPos.y()+ this->height());
    move(globalPos);
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setWindowModality(Qt::NonModal);
    myParent = qobject_cast<EditSegmentDescr*>(parent);
    QStringList matches;
    for (int i = 0; myParent->completer()->setCurrentRow(i); i++)
    {
        //qDebug() << completer()->currentCompletion() << " is match number " << i;
        matches.append(myParent->completer()->currentCompletion());
        addItem(myParent->completer()->currentCompletion());
    }
    int cc = myParent->completer()->completionCount();
    qDebug() << "completion count: " << cc;
    if(cc < 1)
    {
        disconnect(this);
        disconnect(myParent, SIGNAL(textEdited(QString)));

        hide();
    }
    connect(this, SIGNAL(itemClicked(QListWidgetItem*)),this, SLOT(onitemClicked(QListWidgetItem*)));
    connect(myParent, SIGNAL(textEdited(QString)), this, SLOT(hide()));
}

void ListWidget::onitemClicked(QListWidgetItem* item)
{
    QString text = myParent->text();
    //QString ccStr = completer()->completionPrefix();
    text.remove(_prefix);
    text.append(item->text());
    myParent->setText(text);
    myParent->completer()->setCompletionPrefix("");
    hide();
}