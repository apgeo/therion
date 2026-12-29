// Lists the shots and loop errors of a Survex .3d file as text.
#include "img.h"
#include <cmath>
#include <cstdio>

static void print_point(std::FILE * out, const char * name, const img_point & p)
{
  // no negative zeros
  const auto r = [](double x) { return std::round(x * 100.0) / 100.0 + 0.0; };
  std::fprintf(out, "%s %.2f %.2f %.2f\n", name, r(p.x), r(p.y), r(p.z));
}

int main(int argc, char ** argv)
{
  if (argc != 3)
    return 1;
  img * pimg = img_open(argv[1]);
  std::FILE * out = std::fopen(argv[2], "w");
  if ((pimg == nullptr) || (out == nullptr))
    return 1;
  img_point p;
  int item;
  do {
    item = img_read_item(pimg, &p);
    if (item == img_MOVE)
      print_point(out, "move", p);
    else if (item == img_LINE)
      print_point(out, "line", p);
    else if (item == img_ERROR_INFO)
      std::fprintf(out, "error: %d legs, length %.2f, E %.2f H %.2f V %.2f\n", pimg->n_legs, pimg->length, pimg->E, pimg->H, pimg->V);
  } while ((item != img_STOP) && (item != img_BAD));
  std::fclose(out);
  img_close(pimg);
  return item == img_BAD ? 1 : 0;
}
