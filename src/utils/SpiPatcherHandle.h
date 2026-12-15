//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#ifndef __SPIPATCHERHANDLE_HPP__
    #define __SPIPATCHERHANDLE_HPP__

class SpiPatcherHandle {
    public:
        virtual ~SpiPatcherHandle() {}
        virtual void patch()   = 0;
        virtual void unpatch() = 0;
};

#endif /*__SPIPATCHERHANDLE_HPP__*/
