/*
Dwarf Therapist
Copyright (c) 2009 Trey Stout (chmod)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
*/
#ifndef ROTATED_HEADER_H
#define ROTATED_HEADER_H

#include <QHeaderView>
#include <QTimer>
#include "dwarfmodelproxy.h"

class RotatedHeader : public QHeaderView {
    Q_OBJECT
public:
    RotatedHeader(Qt::Orientation orientation, QWidget *parent = 0);
    void paintSection(QPainter *p, const QRect &rect, int idx) const;

    void column_hover(int col);
    void set_last_sorted_idx(int idx);

    QSize sizeHint() const override;
    void setModel(QAbstractItemModel *model) override;
    public slots:
        void read_settings();
        void resizeSection(int logicalIndex, int size );
        void set_index_as_spacer(int idx);
        void clear_spacers();
        void contextMenuEvent(QContextMenuEvent *);

protected:
    void paintEvent(QPaintEvent *event) override;
    bool viewportEvent(QEvent *event) override;
    QSize sectionSizeFromContents(int logicalIndex) const override;
    void leaveEvent(QEvent *e);
    void mouseMoveEvent(QMouseEvent *e);
    void mousePressEvent(QMouseEvent *e);

signals:
    void section_right_clicked(int idx);
    void sort(int, DwarfModelProxy::DWARF_SORT_ROLE, Qt::SortOrder);

private:
    void update_header_geometry();
    void paint_diagonal_section(QPainter &p, int idx, int x, int width) const;
    int diagonal_shift(int y) const;
    QPoint m_p;
    QList<int> m_spacer_indexes;
    bool m_shade_column_headers;
    bool m_header_text_bottom;
    bool m_diagonal;
    QFont m_font;
    int m_hovered_column;
    int m_last_sorted_idx; //tracks the last sorted column from the user. internal column sorting (global sort) can't be shown as the column is hidden
    int m_preferred_height;
    QTimer m_geometry_timer;
    QMetaObject::Connection m_header_data_connection;
    QMetaObject::Connection m_model_reset_connection;

    private slots:
        //! called by a sorting context menu action
        void sort_action();
        //! called by context menu on sections
        void toggle_set_action();
};

#endif
