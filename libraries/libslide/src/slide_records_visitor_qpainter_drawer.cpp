/**
 *   AutoCAD slide library
 *
 *   Copyright (C) 2023-2024 Emanuel Strobel
 *
 *   This program is free software: you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation, either version 3 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program. If not, see <http://gnu.org>.
 */

/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "slide_colors.hpp"
#include "slide_records.hpp"
#include "slide_records_visitor_qpainter_drawer.hpp"

#include <QLineF>
#include <QPolygonF>

namespace libslide {

SlideRecordsVisitorQPainterDrawer::SlideRecordsVisitorQPainterDrawer(QPainter *painter,
                                                                     unsigned src_width,
                                                                     unsigned src_height,
                                                                     double   src_ratio,
                                                                     unsigned dst_x,
                                                                     unsigned dst_y,
                                                                     unsigned dst_width,
                                                                     unsigned dst_height,
                                                                     bool dark_background)
    : _qpainter{painter},
      _dst_x{dst_x},
      _dst_y{dst_y},
      _dst_height{dst_height},
      _last_x{0},
      _last_y{0},
      _color{0},
      _dark{dark_background}
{
    if (src_width == 0 || src_height == 0 || dst_width == 0 || dst_height == 0 || src_ratio <= 0.0) {
        _scale_x = 1.0;
        _scale_y = 1.0;
        return;
    }

    double dst_ratio = static_cast<double>(dst_width) / static_cast<double>(dst_height);

    double new_width = static_cast<double>(dst_width);
    double new_height = static_cast<double>(dst_height);

    if (src_ratio > dst_ratio) {
        new_height = static_cast<double>(dst_width) / src_ratio;
    } else if (src_ratio < dst_ratio) {
        new_width = static_cast<double>(dst_height) * src_ratio;
    }

    _scale_x = new_width / static_cast<double>(src_width);
    _scale_y = new_height / static_cast<double>(src_height);
}

inline
double SlideRecordsVisitorQPainterDrawer::adjust_x(unsigned x) const {
    return x * _scale_x + _dst_x;
}

inline
double SlideRecordsVisitorQPainterDrawer::adjust_y(unsigned y) const {
    // Point (0,0) is located at the lower-left corner.
    return _dst_height - y * _scale_y + _dst_y;
}

void SlideRecordsVisitorQPainterDrawer::accept(SlideRecordVector& r)
{
    int x0 = r.x0(), y0 = r.y0();
    int x1 = r.x1(), y1 = r.y1();

    _qpainter->drawLine(QLineF(adjust_x(x0), adjust_y(y0), adjust_x(x1), adjust_y(y1)));

    _last_x = x0;
    _last_y = y0;
}

void SlideRecordsVisitorQPainterDrawer::accept(SlideRecordOffsetVector& r)
{
    int x0 = _last_x + r.dx0(), y0 = _last_y + r.dy0();
    int x1 = _last_x + r.dx1(), y1 = _last_y + r.dy1();

    _qpainter->drawLine(QLineF(adjust_x(x0), adjust_y(y0), adjust_x(x1), adjust_y(y1)));

    _last_x = x0;
    _last_y = y0;
}

void SlideRecordsVisitorQPainterDrawer::accept(SlideRecordCommonEndpoint& r)
{
    int x0 = _last_x,           y0 = _last_y;
    int x1 = _last_x + r.dx0(), y1 = _last_y + r.dy0();

    _qpainter->drawLine(QLineF(adjust_x(x0), adjust_y(y0), adjust_x(x1), adjust_y(y1)));

    _last_x = x1;
    _last_y = y1;
}

void SlideRecordsVisitorQPainterDrawer::accept(SlideRecordSolidFillPolygon& r)
{
    const auto& vs = r.vertices();
    if (vs.empty()) {
        return;
    }

    QPolygonF polygon;
    polygon.reserve(static_cast<int>(vs.size()));

    for (const auto& [vx, vy] : vs) {
        polygon.append(QPointF(adjust_x(vx), adjust_y(vy)));
    }

    _qpainter->drawPolygon(polygon);
}

void SlideRecordsVisitorQPainterDrawer::accept(SlideRecordColor& r)
{
    uint8_t color = r.color();
    _color = color;

    if (!_dark && color == 7) {
        color = 0;
    }

    RGB rgb = AutoCAD::colors[color];
    QColor qcol(rgb.red, rgb.green, rgb.blue);
    _qpainter->setPen(qcol);
    _qpainter->setBrush(qcol);
}

void SlideRecordsVisitorQPainterDrawer::accept(SlideRecordEndOfFile&)
{
}

} // namespace libslide
