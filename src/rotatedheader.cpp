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

#include "rotatedheader.h"
#include "dwarfmodelproxy.h"
#include "dwarftherapist.h"
#include "defines.h"
#include "defaultfonts.h"
#include "utils.h"
#include <QAction>
#include <QHelpEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QSettings>
#include <QPainter>
#include <QtMath>

namespace {
// The foot of each slanted band stays square with the grid and holds the sort arrow.
constexpr int foot_height = 9;
constexpr int text_margin = 2;
constexpr qreal sqrt_two = 1.4142135623730951;
}

RotatedHeader::RotatedHeader(Qt::Orientation orientation, QWidget *parent)
    : QHeaderView(orientation, parent)
    , m_p(-1, -1)
    , m_diagonal(false)
    , m_hovered_column(-1)
    , m_last_sorted_idx(0)
    , m_preferred_height(150)
{
    setMinimumSectionSize(0);
    setSectionsClickable(true);
    setSortIndicatorShown(true);
    setMouseTracking(true);
    m_geometry_timer.setSingleShot(true);
    connect(&m_geometry_timer, &QTimer::timeout, this, &RotatedHeader::update_header_geometry);
    connect(this, &QHeaderView::sectionCountChanged, this, [this] { m_geometry_timer.start(0); });
    connect(this, &QHeaderView::sectionResized, this, [this](int, int old_size, int new_size) {
        if (m_diagonal)
            viewport()->update();
        if (old_size == 0 || new_size == 0)
            m_geometry_timer.start(0);
    });
    read_settings();
    connect(DT, SIGNAL(settings_changed()), this, SLOT(read_settings()));
}

void RotatedHeader::column_hover(int col) {
    if (col == m_hovered_column)
        return;
    if (!m_diagonal)
        updateSection(m_hovered_column);
    m_hovered_column = col;
    if (m_diagonal)
        viewport()->update();
    else
        updateSection(col);
}

void RotatedHeader::set_last_sorted_idx(int idx) {
    m_last_sorted_idx = idx;
    if (m_diagonal)
        viewport()->update();
}

void RotatedHeader::setModel(QAbstractItemModel *new_model) {
    if (new_model == model())
        return;
    disconnect(m_header_data_connection);
    disconnect(m_model_reset_connection);
    QHeaderView::setModel(new_model);
    if (new_model) {
        // Rebuilds can change many labels at once. Measure once after the batch,
        // including later updates to labor counts and custom column titles.
        m_header_data_connection = connect(new_model, &QAbstractItemModel::headerDataChanged, this,
                [this](Qt::Orientation orientation) {
            if (orientation == Qt::Horizontal)
                m_geometry_timer.start(0);
        });
        m_model_reset_connection = connect(new_model, &QAbstractItemModel::modelReset, this,
                [this] { m_geometry_timer.start(0); });
    }
    m_geometry_timer.start(0);
}

void RotatedHeader::read_settings() {
    QSettings *s = DT->user_settings();
    int pad = s->value("options/grid/cell_padding", 0).toInt();
    int cell_size = s->value("options/grid/cell_size", DEFAULT_CELL_SIZE).toInt();
    cell_size += (2 + 2*pad);
    m_diagonal = s->value("options/grid/header_angle", 90).toInt() == 45;
    m_shade_column_headers = s->value("options/grid/shade_column_headers", true).toBool();
    m_header_text_bottom = s->value("options/grid/header_text_bottom", false).toBool();
    const QFont default_font(DefaultFonts::getHeaderFontName(), DefaultFonts::getHeaderFontSize());
    m_font = s->value("options/grid/header_font", default_font).value<QFont>();
    for(int i=1; i < count(); ++i) {
        if (!m_spacer_indexes.contains(i)) {
            resizeSection(i, cell_size);
        }
    }
    update_header_geometry();
}


void RotatedHeader::paintSection(QPainter *p, const QRect &rect, int idx) const {
    QColor bg = model()->headerData(idx, Qt::Horizontal,Qt::BackgroundColorRole).value<QColor>();

    QBrush grad_brush = QBrush(bg);
    if (m_shade_column_headers) {
        QLinearGradient g(rect.topLeft(), rect.bottomLeft());
        g.setColorAt(0.05, QColor(255, 255, 255, 10));
        g.setColorAt(0.65, bg);
        grad_brush = QBrush(g);
    }

    if (m_spacer_indexes.contains(idx)) {
        p->save();
        p->fillRect(rect.adjusted(0,8,0,0), grad_brush);
        p->restore();
        return;
    }

    QStyleOptionHeader opt;
    opt.rect = rect;
    opt.orientation = Qt::Horizontal;
    opt.section = idx;
    opt.sortIndicator = QStyleOptionHeader::None;

    QStyle::State state = QStyle::State_None;
    if (isEnabled())
        state |= QStyle::State_Enabled;
    if (window()->isActiveWindow())
        state |= QStyle::State_Active;
    if (rect.contains(m_p))
        state |= QStyle::State_MouseOver;
    if (m_last_sorted_idx == idx) {
        if (sortIndicatorOrder() == Qt::AscendingOrder) {
            opt.sortIndicator = QStyleOptionHeader::SortDown;
        } else {
            opt.sortIndicator = QStyleOptionHeader::SortUp;
        }
    }
    if (m_hovered_column == idx) {
        state |= QStyle::State_MouseOver;
    }

    opt.state = state;
    style()->drawControl(QStyle::CE_HeaderSection, &opt, p);

    if (idx > 0)
        p->fillRect(rect.adjusted(1,8,-1,-2), grad_brush);

    if (m_last_sorted_idx == idx) {
        opt.rect = QRect(opt.rect.x() + opt.rect.width()/2 - 5, opt.rect.y(), 10, 8);
        style()->drawPrimitive(QStyle::PE_IndicatorHeaderArrow, &opt, p);
    }

    /* Draw a border around header if column has guides applied
    DwarfModelProxy *prox = static_cast<DwarfModelProxy*>(model());
    DwarfModel *dm = prox->get_dwarf_model();
    int col = dm->selected_col();
    if (dm->selected_col() == idx) {
        p->save();
        p->setPen(Qt::red);
        p->setBrush(Qt::NoBrush);
        p->drawRect(rect);
        p->restore();
    }
    */

    QString data = this->model()->headerData(idx, Qt::Horizontal).toString();
    p->save();
    p->setPen(complement(bg,0.25)); //Qt::black);
    p->setRenderHint(QPainter::TextAntialiasing);
    p->setFont(m_font);
    QFontMetrics fm = p->fontMetrics();

    if (m_header_text_bottom)
    {
        //flip column header text to read from bottom to top
        p->translate(rect.x() + rect.width(), rect.height());
        p->rotate(-90);
        p->drawText(4,-rect.width() + ((rect.width()-fm.height()) / 2),rect.height()-10,rect.width(),1,data);
    }
    else
    {
        p->translate(rect.x(), rect.y());
        p->rotate(90);
        p->drawText(9, -((rect.width()-fm.height()) / 2) - (fm.height()/4), data); //wtf.. i have no idea but it's centered so i'll take it
    }
    p->restore();
}

void RotatedHeader::resizeSection(int logicalIndex, int size) {
    if (m_diagonal && logicalIndex > 0 && !m_spacer_indexes.contains(logicalIndex)) {
        // At 45 degrees the distance between parallel baselines is pitch / sqrt(2).
        const int pitch = qCeil((QFontMetrics(m_font, viewport()).height() + text_margin) * sqrt_two);
        size = qMax(size, pitch);
    }
    QHeaderView::resizeSection(logicalIndex, size);
}

void RotatedHeader::update_header_geometry() {
    const QFontMetrics fm(m_font, viewport());
    int longest = 0;
    for (int i = 1; i < count(); ++i) {
        if (!isSectionHidden(i) && !m_spacer_indexes.contains(i)) {
            const QString title = model()->headerData(i, Qt::Horizontal).toString();
            longest = qMax(longest, fm.boundingRect(title).width());
        }
    }
    const int new_height = m_diagonal
            ? foot_height + 2 * text_margin + qCeil((longest + fm.height()) / sqrt_two)
            : longest + 15;
    if (new_height != m_preferred_height) {
        m_preferred_height = new_height;
        resizeSections();
        updateGeometry();
        emit geometriesChanged();
    }
    viewport()->update();
}

QSize RotatedHeader::sectionSizeFromContents(int idx) const {
    QSize size = QHeaderView::sectionSizeFromContents(idx);
    // The first label leans over the name column. Reserve its overhang even for
    // a fortress with very short names or a view with a long custom title.
    if (m_diagonal && idx == 0)
        size.setWidth(qMax(size.width(), m_preferred_height - foot_height));
    return size;
}

int RotatedHeader::diagonal_shift(int y) const {
    return qMax(0, viewport()->height() - foot_height - y);
}

void RotatedHeader::paintEvent(QPaintEvent *event) {
    if (!m_diagonal) {
        QHeaderView::paintEvent(event);
        return;
    }

    QPainter painter(viewport());
    painter.fillRect(event->rect(), palette().window());
    painter.setFont(m_font);
    painter.setRenderHint(QPainter::Antialiasing);
    const int overhang = diagonal_shift(0);
    for (int i = 0; i < count(); ++i) {
        if (isSectionHidden(i))
            continue;
        const int x = sectionViewportPosition(i);
        const int width = sectionSize(i);
        if (x + width >= event->rect().left() && x - overhang <= event->rect().right())
            paint_diagonal_section(painter, i, x, width);
    }
}

void RotatedHeader::paint_diagonal_section(QPainter &p, int idx, int x, int width) const {
    const int slope_height = diagonal_shift(0);
    const int height = viewport()->height();
    const QPolygonF band({
        QPointF(x - slope_height, 0), QPointF(x + width - slope_height, 0),
        QPointF(x + width, slope_height), QPointF(x + width, height),
        QPointF(x, height), QPointF(x, slope_height)
    });
    QColor bg = model()->headerData(idx, Qt::Horizontal, Qt::BackgroundRole).value<QColor>();
    if (idx == 0 || !bg.isValid())
        bg = palette().button().color();

    QBrush fill(bg);
    if (idx > 0 && m_shade_column_headers) {
        QLinearGradient gradient(0, 0, 0, height);
        gradient.setColorAt(0.05, palette().button().color());
        gradient.setColorAt(0.65, bg);
        fill = gradient;
    }
    p.setBrush(fill);
    p.setPen(palette().mid().color());
    p.drawPolygon(band);
    if (idx == (m_p.y() >= 0 ? logicalIndexAt(m_p) : m_hovered_column)) {
        QColor highlight = palette().highlight().color();
        highlight.setAlpha(50);
        p.setPen(Qt::NoPen);
        p.setBrush(highlight);
        p.drawPolygon(band);
    }
    if (m_spacer_indexes.contains(idx))
        return;

    if (idx == m_last_sorted_idx) {
        QStyleOptionHeader opt;
        opt.initFrom(this);
        opt.orientation = Qt::Horizontal;
        opt.sortIndicator = sortIndicatorOrder() == Qt::AscendingOrder
                ? QStyleOptionHeader::SortDown : QStyleOptionHeader::SortUp;
        opt.rect = QRect(x + (width - 10) / 2, slope_height, 10, foot_height);
        style()->drawPrimitive(QStyle::PE_IndicatorHeaderArrow, &opt, &p, this);
    }
    if (idx == 0)
        return;

    const QString title = model()->headerData(idx, Qt::Horizontal).toString();
    const QFontMetricsF fm(p.fontMetrics());
    const QRectF bounds = fm.boundingRect(title);
    // End the label on the band's centerline, leaving its rotated lower
    // corner clear of the rectangular foot.
    const qreal inset = fm.height() / (2 * sqrt_two) + text_margin;
    p.save();
    p.translate(x + width / 2.0 - inset, slope_height - inset);
    p.rotate(45);
    p.setPen(complement(bg, 0.25));
    p.drawText(QPointF(-bounds.right(), -bounds.center().y()), title);
    p.restore();
}

void RotatedHeader::set_index_as_spacer(int idx) {
    m_spacer_indexes << idx;
}

void RotatedHeader::clear_spacers() {
    m_spacer_indexes.clear();
}

QSize RotatedHeader::sizeHint() const {
    return QSize(32, m_preferred_height);
}

bool RotatedHeader::viewportEvent(QEvent *event) {
    if (m_diagonal) {
        // Project the pointer down its band. Let QHeaderView handle the usual
        // press/release sequence, sorting and model tooltips at that column.
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove: {
            auto *mouse = static_cast<QMouseEvent *>(event);
            const QPointF pos = mouse->localPos() + QPointF(diagonal_shift(mouse->y()), 0);
            QMouseEvent mapped(mouse->type(), pos, mouse->windowPos(), mouse->screenPos(),
                               mouse->button(), mouse->buttons(), mouse->modifiers(), mouse->source());
            const bool result = QHeaderView::viewportEvent(&mapped);
            event->setAccepted(mapped.isAccepted());
            return result;
        }
        case QEvent::ToolTip:
        case QEvent::WhatsThis:
        case QEvent::QueryWhatsThis: {
            auto *help = static_cast<QHelpEvent *>(event);
            const QPoint pos = help->pos() + QPoint(diagonal_shift(help->y()), 0);
            QHelpEvent mapped(help->type(), pos, help->globalPos());
            const bool result = QHeaderView::viewportEvent(&mapped);
            event->setAccepted(mapped.isAccepted());
            return result;
        }
        default:
            break;
        }
    }
    return QHeaderView::viewportEvent(event);
}

void RotatedHeader::mouseMoveEvent(QMouseEvent *e) {
    if (m_diagonal && (m_p.y() < 0 || logicalIndexAt(m_p) != logicalIndexAt(e->pos())))
        viewport()->update();
    m_p = e->pos();
    QHeaderView::mouseMoveEvent(e);
}

void RotatedHeader::mousePressEvent(QMouseEvent *e) {
    m_p = e->pos();
    int idx = logicalIndexAt(e->pos());
    if (idx > 0 && idx < count() && e->button() == Qt::RightButton) {
        emit section_right_clicked(idx);
    }
    QHeaderView::mousePressEvent(e);
}

void RotatedHeader::leaveEvent(QEvent *e) {
    m_p = QPoint(-1, -1);
    if (m_diagonal)
        viewport()->update();
    QHeaderView::leaveEvent(e);
}

void RotatedHeader::contextMenuEvent(QContextMenuEvent *evt) {
    const int shift = m_diagonal ? diagonal_shift(evt->y()) : 0;
    if (logicalIndexAt(evt->x() + shift) != 0)
        return;
    QMenu menu(this);
    menu.addAction("Sort by..");
    menu.addSeparator();
    menu.addAction(QIcon(":img/sort-number.png"), tr("Age Ascending"), this, SLOT(sort_action()))->setData(DwarfModelProxy::DSR_AGE_ASC);
    menu.addAction(QIcon(":img/sort-number-descending.png"),tr("Age Descending"), this, SLOT(sort_action()))->setData(DwarfModelProxy::DSR_AGE_DESC);
    menu.addSeparator();
    menu.addAction(QIcon(":img/sort-number.png"), tr("Body Size Ascending"), this, SLOT(sort_action()))->setData(DwarfModelProxy::DSR_SIZE_ASC);
    menu.addAction(QIcon(":img/sort-number-descending.png"),tr("Body Size Descending"), this, SLOT(sort_action()))->setData(DwarfModelProxy::DSR_SIZE_DESC);
    menu.addSeparator();
    menu.addAction(QIcon(":img/sort-number.png"),tr("ID Ascending"), this, SLOT(sort_action()))->setData(DwarfModelProxy::DSR_ID_ASC);
    menu.addAction(QIcon(":img/sort-number-descending.png"),tr("ID Descending"), this, SLOT(sort_action()))->setData(DwarfModelProxy::DSR_ID_DESC);
    menu.addSeparator();
    menu.addAction(QIcon(":img/sort-alphabet.png"),tr("Name Ascending"), this, SLOT(sort_action()))->setData(DwarfModelProxy::DSR_NAME_ASC);
    menu.addAction(QIcon(":img/sort-alphabet-descending.png"),tr("Name Descending"), this, SLOT(sort_action()))->setData(DwarfModelProxy::DSR_NAME_DESC);
    menu.exec(evt->globalPos());
}

void RotatedHeader::sort_action() {
    QAction *sender = qobject_cast<QAction*>(QObject::sender());
    Qt::SortOrder order;
    DwarfModelProxy::DWARF_SORT_ROLE role = static_cast<DwarfModelProxy::DWARF_SORT_ROLE>(sender->data().toInt());
    if(sender->text().toLower().contains(tr("desc")))
        order = Qt::DescendingOrder;
    else
        order = Qt::AscendingOrder;
    emit sort(0, role, order);
}

void RotatedHeader::toggle_set_action() {
    QAction *sender = qobject_cast<QAction*>(QObject::sender());
    QString set_name = sender->data().toString();
    for(int i = 1; i < count(); ++i) {
        QString col_set_name = model()->headerData(i, Qt::Horizontal,
                                                   Qt::UserRole).toString();
        if (col_set_name == set_name) {
            hideSection(i);
        }
    }
}
