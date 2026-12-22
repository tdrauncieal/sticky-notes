#pragma once

#include <QWidget>

class QLineEdit;
class QTextEdit;
class QHBoxLayout;

class NoteView : public QWidget
{
    Q_OBJECT

public:
    explicit NoteView(int id, QWidget *parent = nullptr);

    int id() const;

    QString title() const;
    QString text() const;
    QString color() const;

    QString previewText(int maxLen = 80) const;

    void setTitle(const QString& title);
    virtual void setText(const QString& text);
    void setColor(const QString& color);

    bool isFavorite() const;
    virtual void setFavorite(bool value);

signals:
    void noteChanged();
    void noteDeleted(int id);
    void favoriteChanged(int id, bool value);
    void contentUpdated(int id);

public slots:
    virtual void save();
    virtual void deleteNote();

protected:
    QColor noteColor() const;
    QColor handleColor() const;
    QColor borderColor() const;

    virtual void updateColorTheme();

protected:
    int m_id;

    QWidget *handle;
    QHBoxLayout *handleLayout;

    QLineEdit *titleEdit;
    QTextEdit *editor;

    QString currentColor;

    bool editingTitle = false;

    QString lastSavedTitle;
    QString lastSavedText;
    QString lastSavedColor;

    bool favorite = false;
    bool lastSaveFavorite = false;
};