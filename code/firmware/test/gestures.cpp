#include "RobotState.h"
#include <cassert>

int main()
{
    Touch touch;
    auto press=[&](uint32_t start,uint32_t duration) {
        assert(touch.update(true,start)==Gesture::None);
        return touch.update(false,start+duration);
    };
    assert(press(0,20)==Gesture::None);
    assert(press(100,100)==Gesture::None);
    assert(touch.update(false,519)==Gesture::None);
    assert(touch.update(false,520)==Gesture::Tap);
    assert(press(800,80)==Gesture::None);
    assert(press(1000,80)==Gesture::Double);
    assert(touch.update(false,1500)==Gesture::None);
    assert(press(2000,1200)==Gesture::Sleep);
    assert(press(4000,4499)==Gesture::Sleep);
    assert(press(10000,4500)==Gesture::Privacy);
    assert(press(UINT32_MAX-120,1300)==Gesture::Sleep);
}
