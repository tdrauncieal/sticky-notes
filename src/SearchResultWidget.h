#pragma once

#include <QWidget>

class QLabel;

class SearchResultWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SearchResultWidget(
        const QString& title,
        const QString& preview,
        const QString& color,
        QWidget* parent = nullptr);

private:
    QLabel* titleLabel;
    QLabel* previewLabel;
};