#include <QFontMetrics>
#include <QPainter>
#include <QSet>
#include <QMap>
#include "text.h"

using namespace MVT;

#define ICON(icon, prop) \
	((!(icon).isNull() && (prop).iconRotate != 0) \
	  ? (icon).transformed(QTransform().rotate((prop).iconRotate)) : (icon))

static QPointF pointAtPercent(const QPolygonF &polygon, qreal t)
{
	if (polygon.isEmpty())
		return QPointF();
	if (polygon.size() == 1)
		return polygon.first();

	qreal totalLength = 0.0;
	QVector<qreal> segmentLengths;
	segmentLengths.reserve(polygon.size() - 1);

	for (int i = 0; i < polygon.size() - 1; i++) {
		qreal len = QLineF(polygon.at(i), polygon.at(i + 1)).length();
		segmentLengths.append(len);
		totalLength += len;
	}
	if (qFuzzyIsNull(totalLength))
		return polygon.first();

	qreal targetDistance = t * totalLength;
	qreal sum = 0.0;

	for (int i = 0; i < segmentLengths.size(); ++i) {
		qreal len = segmentLengths.at(i);

		if (sum + len >= targetDistance) {
			if (qFuzzyIsNull(len))
				return polygon.at(i);
			qreal segmentT = (targetDistance - sum) / len;
			return QLineF(polygon.at(i), polygon.at(i + 1)).pointAt(segmentT);
		}

		sum += len;
	}

	return polygon.last();
}

void Text::addLayer(const Style::Layer &style, VectorTile::Layer *data)
{
	if (data)
		_layers.append(Layer(&style, data));
}

void Text::render(QPainter *painter) const
{
	CTX ctx;
	QRectF rect(_sceneRect);

	for (int i = _layers.size() - 1; i >= 0; i--)
		addSymbols(ctx, _layers.at(i));

	for (int i = 0; i < ctx.items.size(); i++) {
		const TextItem *ti = ctx.items.at(i);
		if (rect.intersects(ti->boundingRect()))
			ti->paint(painter);
	}
}

void Text::addSymbols(CTX &ctx, const Layer &layer) const
{
	Properties prop;

	layer.style->setTextProperties(_zoom, prop.maxWidth, prop.maxAngle,
	  prop.iconRotate, prop.anchor, prop.color, prop.haloColor, prop.font,
	  prop.placement, prop.alignment);

	if (prop.placement != Style::Point)
		ctx.clip = true;

	for (int i = 0; i < layer.data->features().size(); i++)
		addSymbols(ctx, prop, *layer.style, layer.data->features()[i]);
}

void Text::addSymbols(CTX &ctx, const Properties &prop, const Style::Layer &layer,
  VectorTile::Feature &feature) const
{
	if (!layer.match(_zoom, feature))
		return;

	QString label;
	QImage icon;
	layer.symbol(_zoom, _style->sprites(_ratio), feature, label, icon);
	if (label.isEmpty() && icon.isNull())
		return;

	switch (feature.type()) {
		case PBF::GeomType::POINT:
			{const QVector<QPointF> &points = feature.points(_sceneRect.width());
			for (int i = 0; i < points.size(); i++)
				addSymbol(ctx, prop, label, icon, feature.type(), points.at(i));}
			break;
		case PBF::GeomType::LINESTRING:
			{const QVector<QPolygonF> &line = feature.lines(_sceneRect.width());
			for (int i = 0; i < line.size(); i++)
				addSymbol(ctx, prop, label, icon, feature.type(), line.at(i));}
			break;
		case PBF::GeomType::POLYGON:
			addSymbol(ctx, prop, label, icon, feature.type(),
			  feature.polygon(_sceneRect.width()));
			break;
		case PBF::GeomType::UNKNOWN:
			break;
	}
}

template <typename T>
void Text::addSymbol(CTX &ctx, const Properties &prop, const QString &label,
  const QImage &icon, PBF::GeomType type, const T &t) const
{
	TextItem *ti = symbol(prop, label, icon, t);
	if (!ti || !ti->isValid()) {
		delete ti;
		return;
	}
	if ((type != PBF::GeomType::POINT || ctx.clip)
	  && !_sceneRect.contains(ti->boundingRect().toRect())) {
		delete ti;
		return;
	}
	if (ti->collides(ctx.items)) {
		delete ti;
		return;
	}

	ctx.items.append(ti);
}

TextItem *Text::symbol(const Properties &prop, const QString &label,
  const QImage &icon, const QPainterPath &path) const
{
	if (path.isEmpty())
		return 0;

	switch (prop.placement) {
		case Style::Line:
			if (prop.alignment == Style::Viewport)
				return new PointItem(path.pointAtPercent(0.5), label,
				  prop.font, ICON(icon, prop), prop.color, prop.haloColor,
				  prop.anchor, prop.maxWidth);
			else
				return new PathItem(path, label, _sceneRect, prop.font,
				  prop.color, prop.haloColor, ICON(icon, prop), prop.maxAngle);
		default:
			return new PointItem(path.pointAtPercent(0.5), label, prop.font,
			  ICON(icon, prop), prop.color, prop.haloColor, prop.anchor,
			  prop.maxWidth);
	}
}

TextItem *Text::symbol(const Properties &prop, const QString &label,
  const QImage &icon, const QPolygonF &path) const
{
	if (path.isEmpty())
		return 0;

	switch (prop.placement) {
		case Style::Line:
			if (prop.alignment == Style::Viewport)
				return new PointItem(pointAtPercent(path, 0.5), label,
				  prop.font, ICON(icon, prop), prop.color, prop.haloColor,
				  prop.anchor, prop.maxWidth);
			else
				return new PathItem(path, label, _sceneRect, prop.font,
				  prop.color, prop.haloColor, ICON(icon, prop), prop.maxAngle);
		default:
			return new PointItem(pointAtPercent(path, 0.5), label, prop.font,
			  ICON(icon, prop), prop.color, prop.haloColor, prop.anchor,
			  prop.maxWidth);
	}
}

TextItem *Text::symbol(const Properties &prop, const QString &label,
  const QImage &icon, const QPointF &point) const
{
	return new PointItem(point, label, prop.font, ICON(icon, prop), prop.color,
	  prop.haloColor, prop.anchor, prop.maxWidth);
}
