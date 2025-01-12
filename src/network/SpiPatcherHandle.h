//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#ifndef __SPI_PATCHER_HANDLE_H__
#define __SPI_PATCHER_HANDLE_H__
#pragma once

class SpiPatcherHandle {
    public:
        virtual ~SpiPatcherHandle() {}
        virtual void patch() = 0;
        virtual void unpatch() = 0;
};

#endif /*__SPI_PATCHER_HANDLE_H__*/
