#ifndef _PUL_SAVESTATES_
#define _PUL_SAVESTATES_
#include <kamek.hpp>

namespace Pulsar {
namespace SaveStates {

enum Request {
    REQUEST_NONE,
    REQUEST_SAVE,
    REQUEST_LOAD
};

bool WasUsed();
bool IsEnabled(); //the setting is on and the mode allows them
bool HasState();
void SetRequest(Request request); //carried out on the next race frame

}//namespace SaveStates
}//namespace Pulsar
#endif
