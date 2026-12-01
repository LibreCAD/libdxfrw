#include "drw_entities.h"
#include <iomanip>
#include <iostream>
int main() {
  DRW_Arc arc;
  arc.haveExtrusion = true;
  arc.basePoint = DRW_Coord(1.0, 2.0, 3.0);
  arc.extPoint = DRW_Coord(0.0, 0.0, -2.0);
  arc.staangle = 0.25;
  arc.endangle = 1.0;
  arc.applyExtrusion();
  std::cout << std::setprecision(17) << arc.basePoint.x << ' ' << arc.basePoint.y << ' ' << arc.basePoint.z << ' ' << arc.staangle << ' ' << arc.endangle << '\n';
}
