#include <iostream>
#include <vector>
#include <string>
#include <map>
#include <thread>
#include <chrono>
#include <cstdio>
#include <memory>
#include <array>
#include <ctime>
#include <cstdlib>
#include "httplib.h"
#include "json.hpp"
#include <curl/curl.h>

using json = nlohmann::json;

std::vector<std::string> symbols = {"META", "FLL", "NFLX", "NOW"};

//set struct parameters for all neural network predictor
// Dynamic neural network predictor using Alpha Vantage data




json get_nn_predictions() {
    std::array<char, 4096> buffer;
    std::string result;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen("python3 nn_predictor.py", "r"), pclose);
    if (!pipe) {
        std::cerr << "Failed to start Python predictor" << std::endl;
        return json::object();
    }
    
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    
    try {
        return json::parse(result);
    } catch (const std::exception& e) {
        std::cerr << "Failed to parse Python predictor output: " << e.what() << std::endl;
        std::cerr << "Raw output: " << result << std::endl;
        return json::object();
    }
}

struct StockData {
    std::string symbol;
    double price = 100.0;
    double volume = 1000000.0;
    double nn_score = 0.0;
    double rsi = 0.0;
    double returns = 0.0;
    double position = 100.0;
    std::string action = "NO TRADE";
};

std::map<std::string, StockData> stock_positions;
std::map<std::string, std::vector<double>> price_history;
std::map<std::string, double> previous_price;

double calculate_rsi(const std::vector<double>& prices, int period = 14) {
    if (prices.size() <= period) return 0.0;
    double gain = 0.0, loss = 0.0;
    for (size_t i = prices.size() - period; i < prices.size() - 1; ++i) {
        double diff = prices[i + 1] - prices[i];
        if (diff > 0) gain += diff;
        else loss -= diff;
    }
    if (gain + loss == 0) return 50.0;
    double rs = gain / (loss == 0 ? 1e-6 : loss);
    return 100.0 - (100.0 / (1.0 + rs));
}

//set standard position of 100 shares
double calculate_present_return(const std::vector<double>& prices) {
    if (prices.size() < 2) return 0.0;
    
    // Use actual historical prices: yesterday as current, day before as yesterday
    double yesterday_price = prices.back();      // Most recent price (yesterday)
    double day_before_price = prices[prices.size() - 2];  // Second most recent (day before)
    
    double ret = (yesterday_price - day_before_price) / day_before_price;
    
    // Handle negative returns - set to 0 if negative
    if (ret < 0.0) {
        return 0.0;
    } else {
        return ret;
    }
}

// Read from the ALPHA_VANTAGE_API_KEY environment variable
const std::string ALPHA_VANTAGE_API_KEY = std::getenv("ALPHA_VANTAGE_API_KEY") ? std::getenv("ALPHA_VANTAGE_API_KEY") : "";

size_t WriteCallback(void* contents, size_t size, size_t nmemb, std::string* userp) {
    userp->append((char*)contents, size * nmemb);
    return size * nmemb;
}

StockData fetch_real_stock_data(const std::string& symbol) {
    StockData data;
    data.symbol = symbol;
    CURL* curl = curl_easy_init();
    if (!curl) {
        std::cerr << "Failed to initialize CURL for " << symbol << std::endl;
        return data;
    }
    std::string url = "https://www.alphavantage.co/query?function=TIME_SERIES_DAILY&symbol=" +
                      symbol + "&apikey=" + ALPHA_VANTAGE_API_KEY + "&outputsize=compact";
    std::string response;
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    CURLcode res = curl_easy_perform(curl);
        curl_easy_cleanup(curl);

    if (res == CURLE_OK) {
        try {
            auto j = json::parse(response);
            auto& timeseries = j["Time Series (Daily)"];
            if (!timeseries.is_object()) throw std::runtime_error("No time series data");
            
            // Get the latest price and also populate price history
            auto it = timeseries.begin();
            if (it != timeseries.end()) {
                data.price = std::stod(it.value()["4. close"].get<std::string>());
                data.volume = std::stod(it.value()["5. volume"].get<std::string>());
                
                // Also populate price history with recent data
                auto& history = price_history[symbol];
                if (history.empty()) {
                    // Add the last 20 days of prices to history
                    int count = 0;
                    for (auto& [date, values] : timeseries.items()) {
                        if (count >= 20) break;
                        double price = std::stod(values["4. close"].get<std::string>());
                        history.push_back(price);
                        count++;
                    }
                    // Don't reverse - keep chronological order (oldest first)
                    std::cout << "Initialized price history for " << symbol << " with " << history.size() << " points" << std::endl;
                    
                    // Debug: show first few prices
                    if (history.size() >= 3) {
                        std::cout << symbol << " - Price 1: " << history[0] << ", Price 2: " << history[1] << ", Price 3: " << history[2] << std::endl;
                    }
                }
            }
        } catch (...) {
            std::cerr << "Failed to parse Alpha Vantage response for " << symbol << std::endl;
        }
    } else {
        std::cerr << "Failed to fetch data for " << symbol << std::endl;
    }
    return data;
}



void trading_loop() {
    // Run initial update when program starts
    bool initial_update_done = false;
    
    while (true) {
        // Get current time
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        std::tm* tm = std::localtime(&time_t);
        
        // Check if it's 5 PM (17:00) or if we need initial update
        if ((tm->tm_hour == 17 && tm->tm_min == 0) || !initial_update_done) {
            std::cout << "=== 5 PM UPDATE - " << std::ctime(&time_t) << "===" << std::endl;
            
            json predictions = get_nn_predictions();
            for (const auto& symbol : symbols) {
                StockData& data = stock_positions[symbol];
                data.symbol = symbol;
                
                // Fetch real price and volume
                StockData fetched = fetch_real_stock_data(symbol);
                if (fetched.price > 0.0) data.price = fetched.price;
                if (fetched.volume > 0.0) data.volume = fetched.volume;
                
                // Update price history
                auto& history = price_history[symbol];
                history.push_back(data.price);
                if (history.size() > 100) history.erase(history.begin());
                
                // Calculate RSI
                double rsi = calculate_rsi(history);
                data.rsi = rsi;
                std::cout << symbol << " - Price: " << data.price << ", History size: " << history.size() << ", RSI: " << rsi << std::endl;
                
                // Calculate returns
                double ret = calculate_present_return(history);
                data.returns = ret;
                std::cout << symbol << " - Daily Return: " << (ret * 100) << "%" << std::endl;
                
                // Get NN score with better error handling
                double nn_score = 0.0;
                if (predictions.contains(symbol)) {
                    if (predictions[symbol].contains("prediction")) {
                        nn_score = predictions[symbol]["prediction"];
                    } else if (predictions[symbol].contains("error")) {
                        std::cerr << "NN Error for " << symbol << ": " << predictions[symbol]["error"] << std::endl;
                    }
                }
                data.nn_score = nn_score;
                std::cout << symbol << " - NN Score: " << nn_score << std::endl;
                
                // --- Trading Logic ---
                if (nn_score > 0.2 && rsi > 70) {
                    data.action = "BUY";
                    std::cout << "BUY " << symbol << " (NN: " << nn_score << ", RSI: " << rsi << ", Returns: " << ret << ")\n";
                } else {
                    data.action = "NO TRADE";
                    std::cout << "NO TRADE " << symbol << " (NN: " << nn_score << ", RSI: " << rsi << ", Returns: " << ret << ")\n";
                }
                stock_positions[symbol] = data;
            }
            
            initial_update_done = true;
            
            // Sleep for 1 minute to avoid multiple updates at 5 PM
            std::this_thread::sleep_for(std::chrono::minutes(1));
        } else {
            // Sleep for 1 minute and check again
            std::this_thread::sleep_for(std::chrono::minutes(1));
        }
    }
}

int main() {
    // Initialize CURL
    curl_global_init(CURL_GLOBAL_DEFAULT);
    
    std::thread trade_thread(trading_loop);
    httplib::Server svr;
    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        std::string html = R"(
        <html><head>
        <title>Daily Stock Positions & NN Predictions (Updates at 5 PM)</title>
        </head><body>
        <h2>Daily Stock Positions & NN Predictions</h2>
        <p><em>Updates daily at 5:00 PM</em></p>
        <table border=1><tr><th>Stock</th><th>Price</th><th>Volume</th><th>NN Score</th><th>RSI</th><th>Returns</th><th>Action</th></tr>
        )";
        for (const auto& [symbol, data] : stock_positions) {
            html += "<tr><td>" + symbol + "</td><td>" + std::to_string(data.price) + "</td><td>" + std::to_string(data.volume) + "</td><td>" + std::to_string(data.nn_score) + "</td><td>" + std::to_string(data.rsi) + "</td><td>" + std::to_string(data.returns) + "</td><td>" + data.action + "</td></tr>";
        }
        html += "</table></body></html>";
        res.set_content(html, "text/html");
    });
    svr.Get("/api", [](const httplib::Request&, httplib::Response& res) {
        json out;
        for (const auto& [symbol, data] : stock_positions) {
            out[symbol] = {
                {"price", data.price},
                {"volume", data.volume},
                {"nn_score", data.nn_score},
                {"rsi", data.rsi},
                {"returns", data.returns},
                {"action", data.action}
            };
        }
        res.set_content(out.dump(), "application/json");
    });
    std::cout << "Serving live dashboard at http://localhost:8080/ ..." << std::endl;
    svr.listen("localhost", 8080);
    trade_thread.join();
    
    // Cleanup CURL
    curl_global_cleanup();
    return 0;
}

