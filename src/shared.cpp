#include "shared.hpp"
#include <string>
using namespace std;

string modeToString(Mode mode) {
    switch (mode) {
    case Mode::Normal:
        return "NORMAL";
    case Mode::Insert:
        return "INSERT";
    case Mode::Confirm:
        return "CONFIRM";
    }
}
