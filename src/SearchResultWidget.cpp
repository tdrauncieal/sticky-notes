#include "SearchResultWidget.h"

#include <QLabel>
#include <QVBoxLayout>
#include <QColor>

SearchResultWidget::SearchResultWidget(
    const QString& title,
    const QString& preview,
    const QString& color,
    QWidget* parent)
    : QWidget(parent)
{
    auto* layout =
        new QVBoxLayout(this);

    layout->setContentsMargins(
        6, 4, 6, 4);

    layout->setSpacing(2);

    titleLabel =
        new QLabel(title);

    previewLabel =
        new QLabel(preview);

    titleLabel->setTextFormat(Qt::PlainText);
    previewLabel->setTextFormat(Qt::PlainText);

    QFont titleFont =
        titleLabel->font();

    titleFont.setBold(true);

    titleLabel->setFont(titleFont);

    QFont previewFont =
        previewLabel->font();

    previewFont.setPointSizeF(
        previewFont.pointSizeF() * 0.85);

    previewLabel->setFont(
        previewFont);

    previewLabel->setWordWrap(true);

    layout->addWidget(titleLabel);
    layout->addWidget(previewLabel);

    QColor c(color);

    c.setAlpha(80);

    setStyleSheet(
        QString(
            "background:"
            "rgba(%1, %2, %3, %4);"
        ).arg(c.red())
         .arg(c.green())
         .arg(c.blue())
         .arg(c.alpha()));
}