#ifndef RST_SCORING_H
#define RST_SCORING_H

long served_contribution(int total_price, long time_to_serve, long patience_budget);
long leave_penalty(int total_price, long patience_budget, int dishes_served);

#endif
