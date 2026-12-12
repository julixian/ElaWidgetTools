#include "ElaSlider.h"

#include <QEvent>

#include "ElaSliderStyle.h"
ElaSlider::ElaSlider(QWidget* parent)
    : QSlider(parent)
{
    setOrientation(Qt::Horizontal);
    auto* sliderStyle = new ElaSliderStyle(style());
    sliderStyle->setParent(this);
    setStyle(sliderStyle);
}

ElaSlider::ElaSlider(Qt::Orientation orientation, QWidget* parent)
    : QSlider(orientation, parent)
{
    auto* sliderStyle = new ElaSliderStyle(style());
    sliderStyle->setParent(this);
    setStyle(sliderStyle);
}

ElaSlider::~ElaSlider() = default;
