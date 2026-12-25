// What somebody chose stays chosen the next time. A window keeps it in a small text file in the user's own folder, a
// web page in the browser.
#pragma once

namespace vv {

double kept(const char* name, double otherwise);
void keep(const char* name, double value);

}  // namespace vv
