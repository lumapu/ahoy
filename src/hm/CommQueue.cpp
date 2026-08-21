//-----------------------------------------------------------------------------
// Ahoy, https://github.com/lumpapu/ahoy
// Creative Commons - http://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#include "CommQueue.hpp"

CommQueue::CommQueue()
    : wrPtr {0}
    , rdPtr {0}
    , pendingCount {0}
{
    #if defined(ESP32)
    this->mutex = xSemaphoreCreateBinaryStatic(&this->mutex_buffer);
    xSemaphoreGive(this->mutex);
    #endif
}

CommQueue::~CommQueue() {
    vSemaphoreDelete(this->mutex);
}

void CommQueue::addPriorityCommand(Inverter *iv, HmPacketId pid, uint8_t sub) {
    QueueElement q(iv, pid, sub);
    xSemaphoreTake(this->mutex, portMAX_DELAY);
    if(!isIncluded(&q)) {
        dec(&this->rdPtr);
        this->queue[this->rdPtr] = std::move(q); // place it at the very front
        ++this->pendingCount;
    }
    xSemaphoreGive(this->mutex);
}

void CommQueue::addCommand(Inverter *iv,  HmPacketId pid, uint8_t sub) {
    QueueElement q(iv, pid, sub);
    xSemaphoreTake(this->mutex, portMAX_DELAY);
    if(!isIncluded(&q)) {
        this->queue[this->wrPtr] = std::move(q); // place it at the end
        inc(&this->wrPtr);
        ++this->pendingCount;
    }
    xSemaphoreGive(this->mutex);
}

uint8_t CommQueue::getFillState(void) const {
    return this->pendingCount;
}

uint8_t CommQueue::getMaxFill(void) const {
    return QueueSize;
}

void CommQueue::add(QueueElement q) {
    xSemaphoreTake(this->mutex, portMAX_DELAY);
    this->queue[this->wrPtr] = std::move(q);
    inc(&this->wrPtr);
    ++this->pendingCount;
    xSemaphoreGive(this->mutex);
}

void CommQueue::add(QueueElement *q, bool rstAttempts) {
    xSemaphoreTake(this->mutex, portMAX_DELAY);
    if(rstAttempts) {
        q->attempts = DefaultAttempts;
        q->attemptsMax = DefaultAttempts;
    }
    this->queue[this->wrPtr] = std::move(*q);
    inc(&this->wrPtr);
    ++this->pendingCount;
    xSemaphoreGive(this->mutex);
}

void CommQueue::get(std::function<void(bool valid, QueueElement *q)> cb) {
    xSemaphoreTake(this->mutex, portMAX_DELAY);
    if(this->rdPtr == this->wrPtr) {
        xSemaphoreGive(this->mutex);
        cb(false, nullptr); // empty
    } else {
        QueueElement el = std::move(this->queue[this->rdPtr]);
        inc(&this->rdPtr);
        if(this->pendingCount > 0)
            --this->pendingCount;
        xSemaphoreGive(this->mutex);
        cb(true, &el);
    }
}

void CommQueue::cmdReset(QueueElement *q) {
    q->attempts = DefaultAttempts;
    q->attemptsMax = DefaultAttempts;
    if(q->pid == HmPacketId::ControlCommand) {
        if(q->nextTryTs == 0) {
            if(q->iv->info.firmwareVersion >= 10112)
                q->nextTryTs = millis() + 3600; // 3.6s were measured before this modification was done
        }
    }
    add(q); // add to the end again
}

void CommQueue::cmdRequeue(QueueElement *q) {
    // do not restore DefaultAttempts, but add again
    add(q, false);
}

void CommQueue::inc(uint8_t *ptr) {
    if(++(*ptr) >= QueueSize)
        *ptr = 0;
}
void CommQueue::dec(uint8_t *ptr) {
    if((*ptr) == 0)
        *ptr = QueueSize-1;
    else
        --(*ptr);
}

bool CommQueue::isIncluded(const QueueElement *q) {
    uint8_t ptr = this->rdPtr;
    while (ptr != this->wrPtr) {
        if(this->queue[ptr].pid == q->pid) {
            if(this->queue[ptr].iv->getIndex() == q->iv->getIndex()) {
                if(this->queue[ptr].sub == q->sub)
                    return true;
            }
        }
        inc(&ptr);
    }
    return false;
}
