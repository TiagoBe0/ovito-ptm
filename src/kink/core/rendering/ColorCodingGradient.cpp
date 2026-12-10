////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2025 OVITO GmbH, Germany
//
//  This file is part of OVITO (Open Visualization Tool).
//
//  OVITO is free software; you can redistribute it and/or modify it either under the
//  terms of the GNU General Public License version 3 as published by the Free Software
//  Foundation (the "GPL") or, at your option, under the terms of the MIT License.
//  If you do not alter this notice, a recipient may use your version of this
//  file under either the GPL or the MIT License.
//
//  You should have received a copy of the GPL along with this program in a
//  file LICENSE.GPL.txt.  You should have received a copy of the MIT License along
//  with this program in a file LICENSE.MIT.txt
//
//  This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY KIND,
//  either express or implied. See the GPL or the MIT License for the specific language
//  governing rights and limitations.
//
////////////////////////////////////////////////////////////////////////////////////////

#include <kink/core/Core.h>
#include <kink/core/dataset/data/DataBuffer.h>
#include "ColorCodingGradient.h"

namespace Kink {

IMPLEMENT_ABSTRACT_KINK_CLASS(ColorCodingGradient);
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingHSVGradient);
KINK_CLASSINFO(ColorCodingHSVGradient, "DisplayName", "Rainbow");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingGrayscaleGradient);
KINK_CLASSINFO(ColorCodingGrayscaleGradient, "DisplayName", "Grayscale");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingHotGradient);
KINK_CLASSINFO(ColorCodingHotGradient, "DisplayName", "Hot");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingJetGradient);
KINK_CLASSINFO(ColorCodingJetGradient, "DisplayName", "Jet");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingBlueWhiteRedGradient);
KINK_CLASSINFO(ColorCodingBlueWhiteRedGradient, "DisplayName", "Blue-White-Red");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingViridisGradient);
KINK_CLASSINFO(ColorCodingViridisGradient, "DisplayName", "Viridis");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingMagmaGradient);
KINK_CLASSINFO(ColorCodingMagmaGradient, "DisplayName", "Magma");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingFastGradient);
KINK_CLASSINFO(ColorCodingFastGradient, "DisplayName", "Fast");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingCyclicHSVGradient);
KINK_CLASSINFO(ColorCodingCyclicHSVGradient, "DisplayName", "Cyclic Rainbow");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingTableGradient);
KINK_CLASSINFO(ColorCodingTableGradient, "DisplayName", "User table");
IMPLEMENT_CREATABLE_KINK_CLASS(ColorCodingImageGradient);
KINK_CLASSINFO(ColorCodingImageGradient, "DisplayName", "User image");

DEFINE_PROPERTY_FIELD(ColorCodingImageGradient, image);
DEFINE_PROPERTY_FIELD(ColorCodingImageGradient, imagePath);
DEFINE_PROPERTY_FIELD(ColorCodingTableGradient, table);

/******************************************************************************
* Returns a buffer with the RGB color values of this color gradient.
******************************************************************************/
ConstDataBufferPtr ColorCodingGradient::getColorMap()
{
    if(!_colorGradientMap) {
        constexpr size_t tableSize = 256;
        BufferFactory<ColorG> colorsArray(tableSize);
        for(size_t i = 0; i < tableSize; i++)
            colorsArray[i] = const_cast<ColorCodingGradient*>(this)->valueToColor((GraphicsFloatType)i / (tableSize - 1));
        _colorGradientMap = colorsArray.take();
    }
    return _colorGradientMap;
}

/******************************************************************************
* Converts a scalar value to a color value.
******************************************************************************/
Color ColorCodingTableGradient::valueToColor(FloatType t) const
{
    KINK_ASSERT(t >= 0.0 && t <= 1.0);
    if(table().empty()) return Color(0,0,0);
    if(table().size() == 1) return table()[0];
    t *= (table().size() - 1);
    FloatType t0 = std::floor(t);
    const Color& c1 = table()[(size_t)t0];
    const Color& c2 = table()[(size_t)std::ceil(t)];
    return c1 * (FloatType(1) - (t - t0)) + c2 * (t - t0);
}

/******************************************************************************
* Loads the given image file from disk.
******************************************************************************/
void ColorCodingImageGradient::loadImage(const QString& filename)
{
    QImage image(filename);
    if(image.isNull())
        throw Exception(tr("Could not load image file '%1'.").arg(filename));
    setImage(image);
    setImagePath(filename);
}

/******************************************************************************
* Converts a scalar value to a color value.
******************************************************************************/
Color ColorCodingImageGradient::valueToColor(FloatType t) const
{
    KINK_ASSERT(t >= 0.0 && t <= 1.0);
    if(image().isNull())
        return Color(0,0,0);
    QPoint p;
    if(image().width() > image().height())
        p = QPoint(std::min((int)(t * image().width()), image().width()-1), 0);
    else
        p = QPoint(0, std::min((int)(t * image().height()), image().height()-1));
    return Color(image().pixel(p));
}

}   // End of namespace
