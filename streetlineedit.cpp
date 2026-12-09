#include "streetlineedit.h"
#include "parameters.h"
#include "sql.h"
#include <qabstractitemview.h>
#include "segmentselectionwidget.h"
StreetLineEdit::StreetLineEdit(QWidget* parent)
    :    QLineEdit(parent) {
    //setCompleter(new QCompleter(new QStringListModel({"apple", "banana", "cherry"})));
}

void StreetLineEdit::keyPressEvent(QKeyEvent *e)  {
    if (e->key() == Qt::Key_Space) {
        // Reset completer: clear prefix and reapply model
        completer()->setCompletionPrefix("");
        completer()->setModel(new QStringListModel(*SegmentSelectionWidget::streets()+abbrevList));
        // Optionally, hide the popup
        completer()->popup()->hide();
    }
    QLineEdit::keyPressEvent(e);
}

void StreetLineEdit::configure()
{
    Parameters parms;
    if(SQL::instance()->getParameters(&parms, Configuration::instance()->currConnection->servertype()))
    {
        abbrevList = parms.abbrevList();
    }
    setCompleter(new QCompleter(*SegmentSelectionWidget::streets()+abbrevList));

    completer()->setCompletionPrefix("");
    completer()->setModel(new QStringListModel(*SegmentSelectionWidget::streets()+abbrevList));

}