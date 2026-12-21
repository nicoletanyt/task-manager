#include "shared.hpp"
#include <string>
using namespace std;

string modeToString(Mode mode) {
    switch (mode) {
    case Mode::Normal:
        return "Normal";
    case Mode::Insert:
        return "Insert";
    }
}
