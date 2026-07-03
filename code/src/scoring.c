#include "scoring.h"

#include <math.h>

long served_contribution(int total_price, long time_to_serve, long patience_budget)
{
    double factor = 1.0 - (double)time_to_serve / (double)patience_budget;
    return (long)ceil((double)total_price * factor);
}

long leave_penalty(int total_price, long patience_budget, int dishes_served)
{
    double ratio = (double)patience_budget / (double)(1 + dishes_served);
    return (long)ceil((double)total_price * log2(1.0 + ratio));
}
