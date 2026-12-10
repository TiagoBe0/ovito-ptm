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
#include <kink/core/utilities/io/ObjectLoadStream.h>
#include <kink/core/oo/KinkClass.h>
#include "KinkObject.h"

namespace Kink {

// The class descriptor instance for the KinkObject class.
const KinkClass KinkObject::__OOClass_instance{QStringLiteral("KinkObject"), nullptr, KINK_PLUGIN_NAME, nullptr};

#ifdef KINK_DEBUG
/******************************************************************************
* Destructor.
******************************************************************************/
KinkObject::~KinkObject()
{
    KINK_CHECK_OBJECT_POINTER(this);
    KINK_ASSERT(!isBeingConstructed());
    KINK_ASSERT(isBeingDeleted());
    _magicAliveCode = 0xFEDCBA87;
}
#endif

/******************************************************************************
* Internal method that calls this object's aboutToBeDeleted() routine.
* It is automatically called when the object's reference counter reaches zero.
******************************************************************************/
void KinkObject::deleteObjectInternal() noexcept
{
    KINK_CHECK_OBJECT_POINTER(this);
    KINK_ASSERT(!isBeingDeleted());
    KINK_ASSERT(!isBeingConstructed());

    // Mark this object as being deleted.
    _flags.setFlag(BeingDeleted);
    aboutToBeDeleted();
}

/******************************************************************************
* Prints an object to Qt debug stream.
******************************************************************************/
QDebug operator<<(QDebug dbg, const KinkObject* o)
{
    QDebugStateSaver saver(dbg);
    if(!o)
        return dbg << "KinkObject(0x0)";
    dbg.nospace() << o->getOOClass().className() << '(' << (const void *)o << ')';
    return dbg;
}

}   // End of namespace
