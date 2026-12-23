#pragma once

#include <QDialog>
#include "LinkHandler.h"

class QLineEdit;
class QListWidget;
class QComboBox;

class LinkDialog : public QDialog
{
    Q_OBJECT
public:
    LinkDialog(QWidget* parent, const QString& label, const QString& target, bool editing,
               const QList<NoteTarget>& notes = {});
    QString markdown() const;

private:
    QComboBox* type;
    QListWidget* destinations;
    QLineEdit* description;
    QLineEdit* address;
};
