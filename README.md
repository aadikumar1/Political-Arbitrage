# Political Arbitrage

Detects and trades on price moves around stocks traded by U.S. politicians. The project pairs congressional trade metadata (politician, party, sector, trade size) with market data. A neural network uses them to flag likely "arbitrage" periods: short windows where a political trade surge comes before an unusual price move. A C++ trade placer then combines the model's probability with RSI to issue BUY / NO TRADE signals and serves them on a live local dashboard.

> **Disclaimer:** This is a research and educational project. It is not financial advice, and it does not place real orders with a broker.

## How it works

```
 historical data (yfinance)                 live data (Alpha Vantage)
            │                                          │
            ▼                                          ▼
 political_arbitrage_detector.py  ──►  trained_model.pkl  ──►  nn_predictor.py
   • surge + arbitrage scoring                                   • builds 11 live features
   • trains MLP (128-64-32)                                      • outputs JSON probabilities
   • charts & analysis                                                    │
                                                                          ▼
                                                              tradeplacer (C++)
                                                                • RSI + daily returns
                                                                • BUY if NN > 0.2 and RSI > 70
                                                                • dashboard on :8080
```

**Model features (11):** the last 5 daily returns, the volume ratio, 2 political-surge indicators, and 3 politician metadata flags (party, sector, trade-size bucket).

**Tracked stocks:**

| Ticker | Politician   | Party      | Sector     | Trade size |
|--------|--------------|------------|------------|------------|
| META   | John McGuire | Republican | Technology | $1K–5K     |
| NFLX   | John McGuire | Republican | Technology | $1K–5K     |
| NOW    | John McGuire | Republican | Technology | $1K–5K     |
| FLL    | Susie Lee    | Democratic | Gaming     | $50K–100K  |

## Repository layout

```
.
├── src/
│   ├── political_arbitrage_detector.py  # Historical analysis, visualizations, model training
│   ├── nn_predictor.py                  # Live inference on Alpha Vantage data (JSON output)
│   └── tradeplacer.cpp                  # Trading loop + HTTP dashboard/API
├── notebooks/
│   └── polstocks.ipynb                  # Exploration: correlations, random forest, MLP, Markowitz portfolio
├── docs/
│   └── DEV_NOTES.md                     # Workflow notes and TODOs
├── Makefile
├── requirements.txt
└── .env.example
```

## Getting started

### Prerequisites

- Python 3.9+
- A C++17 compiler and libcurl (macOS: included with Xcode CLT; Debian/Ubuntu: `sudo apt install libcurl4-openssl-dev`)
- A free [Alpha Vantage API key](https://www.alphavantage.co/support/#api-key)

### Setup

```bash
git clone https://github.com/aadikumar1/Political-Arbitrage.git
cd Political-Arbitrage

python3 -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt

export ALPHA_VANTAGE_API_KEY=your_key_here
```

### 1. Train the model

```bash
make train
```

This runs the historical detection from 2020 to 2025, prints the analysis, shows the charts, and writes `src/trained_model.pkl` and `src/arbitrage_results.pkl`.

### 2. Build and run the trade placer

```bash
make run
```

`make` downloads the header-only dependencies ([cpp-httplib](https://github.com/yhirose/cpp-httplib) and [nlohmann/json](https://github.com/nlohmann/json)) into `src/third_party/`, compiles `tradeplacer`, and starts it. The trade placer runs an update when it starts and again every day at 5 PM local time.

- Dashboard: <http://localhost:8080/>
- JSON API: <http://localhost:8080/api>

Example `/api` response:

```json
{
  "META": { "price": 585.2, "volume": 12000000, "nn_score": 0.31, "rsi": 72.4, "returns": 0.012, "action": "BUY" }
}
```

### Run the predictor on its own

```bash
cd src && python3 nn_predictor.py
```

### Explore the notebook

```bash
jupyter notebook notebooks/polstocks.ipynb
```

## Roadmap

See [docs/DEV_NOTES.md](docs/DEV_NOTES.md): stop-loss and risk management, a 24-hour trade limit, consistent RSI between the Python and C++ code, reusing the training scaler at inference time, and more frequent dashboard updates.

## Tech stack

Python (pandas, NumPy, scikit-learn, SciPy, yfinance, matplotlib, seaborn) · C++17 (libcurl, cpp-httplib, nlohmann/json) · Alpha Vantage API
