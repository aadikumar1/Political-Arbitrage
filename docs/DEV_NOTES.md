# Development Notes

## Trade placer workflow

1. Feed neural-network inputs into `nn_predictor.py` and get the expected arbitrage probability.
2. Pull Alpha Vantage data via CURL for each tracked (politician-traded) stock.
3. Trade-placer logic: act when the NN probability passes a threshold; set limits.
4. Risk management: integrate a stop loss.
5. Localhost dashboard with per-stock dynamic updates.

## TODO

- Enforce a 24-hour trade limit
- Fix RSI calculation (C++ and Python implementations differ)
- Make the NN predictor fully dynamic (reuse the training scaler instead of ad-hoc normalization)
- Refactor vector-based helper functions to use clearer operator/parameter definitions
- Switch the dashboard from a daily 5 PM update to every 2 hours

## Manual build

```bash
cd src
g++ -std=c++17 tradeplacer.cpp -o tradeplacer -Ithird_party -lpthread -lcurl
```
