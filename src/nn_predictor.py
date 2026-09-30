#!/usr/bin/env python3
"""
Dynamic Neural Network Predictor for C++ Trade Placer
This script loads the trained arbitrage detection model and uses live Alpha Vantage data
to provide real-time predictions for all metadata stocks.
"""

import os
import sys
import json
import numpy as np
import pickle
import requests
from sklearn.neural_network import MLPClassifier
from sklearn.preprocessing import StandardScaler

def get_politician_metadata():
    return {
        'META': {'politician': 'John McGuire', 'party': 'Republican', 'sector': 'Technology', 'volume': '1K-5K'},
        'NFLX': {'politician': 'John McGuire', 'party': 'Republican', 'sector': 'Technology', 'volume': '1K-5K'},
        'NOW': {'politician': 'John McGuire', 'party': 'Republican', 'sector': 'Technology', 'volume': '1K-5K'},
        'FLL': {'politician': 'Susie Lee', 'party': 'Democratic', 'sector': 'Gaming', 'volume': '50K-100K'}
    }

def get_stocks():
    return list(get_politician_metadata().keys())

def get_metadata_features(stock_symbol):
    politician_metadata = get_politician_metadata()
    if stock_symbol in politician_metadata:
        metadata = politician_metadata[stock_symbol]
        return [
            1 if metadata['party'] == 'Republican' else 0,
            1 if metadata['sector'] == 'Technology' else 0,
            1 if metadata['volume'] == '1K-5K' else 0
        ]
    else:
        return [0, 0, 0]

def load_model():
    try:
        with open('trained_model.pkl', 'rb') as f:
            model = pickle.load(f)
        return model
    except Exception as e:
        print(f"Error loading model: {e}", file=sys.stderr)
        return None

def fetch_alpha_vantage_data(symbol, api_key=None):
    """Fetch live stock data from Alpha Vantage"""
    api_key = api_key or os.environ.get("ALPHA_VANTAGE_API_KEY", "")
    try:
        url = f"https://www.alphavantage.co/query?function=TIME_SERIES_DAILY&symbol={symbol}&apikey={api_key}&outputsize=compact"
        response = requests.get(url, timeout=10)
        data = response.json()
        
        if "Time Series (Daily)" not in data:
            return None
            
        timeseries = data["Time Series (Daily)"]
        prices = []
        volumes = []
        
        # Get last 20 days of data
        count = 0
        for date, values in timeseries.items():
            if count >= 20:
                break
            prices.append(float(values["4. close"]))
            volumes.append(float(values["5. volume"]))
            count += 1
        
        # Reverse to get chronological order (oldest first)
        prices.reverse()
        volumes.reverse()
        
        return prices, volumes
    except Exception as e:
        print(f"Error fetching data for {symbol}: {e}", file=sys.stderr)
        return None

def calculate_rsi(prices, period=14):
    """Calculate RSI properly"""
    if len(prices) < period + 1:
        return 50.0  # Neutral RSI if not enough data
    
    deltas = np.diff(prices)
    gains = np.where(deltas > 0, deltas, 0)
    losses = np.where(deltas < 0, -deltas, 0)
    
    # Calculate average gains and losses
    avg_gain = np.mean(gains[-period:])
    avg_loss = np.mean(losses[-period:])
    
    if avg_loss == 0:
        return 100.0
    
    rs = avg_gain / avg_loss
    rsi = 100 - (100 / (1 + rs))
    return rsi

def calculate_features_from_live_data(symbol):
    """Calculate features from live Alpha Vantage data"""
    data = fetch_alpha_vantage_data(symbol)
    if not data:
        return None
        
    prices, volumes = data
    
    if len(prices) < 6 or len(volumes) < 6:
        return None
    
    # Calculate returns (last 5 days)
    returns = []
    for i in range(1, len(prices)):
        if prices[i-1] > 0:
            ret = (prices[i] - prices[i-1]) / prices[i-1]
            returns.append(ret)
    
    if len(returns) < 5:
        return None
    
    # Get last 5 returns
    latest_returns = returns[-5:]
    
    # Calculate volume ratio
    volume_ratio = volumes[-1] / volumes[-2] if volumes[-2] > 0 else 1.0
    
    # Calculate RSI
    rsi = calculate_rsi(prices)
    
    # Calculate political surge indicators (based on RSI and volume)
    # These should be more sophisticated in a real implementation
    political_surge_1 = min(rsi / 100.0, 1.0)  # Normalize RSI to 0-1
    political_surge_2 = min(volume_ratio, 2.0) / 2.0  # Normalize volume ratio to 0-1
    
    # Get metadata features
    metadata_features = get_metadata_features(symbol)
    
    # Combine all features (11 total: 5 returns + 1 volume + 2 surge + 3 metadata)
    features = latest_returns + [volume_ratio, political_surge_1, political_surge_2] + metadata_features
    
    return features

def normalize_features(features):
    """Normalize features to match training data scale"""
    # Simple normalization - in production, you'd use the same scaler from training
    features = np.array(features)
    
    # Normalize returns to reasonable range
    features[:5] = np.clip(features[:5], -0.5, 0.5)  # Clip returns to ±50%
    
    # Normalize volume ratio
    features[5] = np.clip(features[5], 0.1, 10.0)  # Volume ratio between 0.1 and 10
    
    # Normalize surge indicators
    features[6:8] = np.clip(features[6:8], 0.0, 1.0)  # Surge indicators 0-1
    
    # Metadata features are already 0-1, no need to normalize
    
    return features

def predict_all():
    model = load_model()
    if model is None:
        return {"error": "Failed to load model"}
    
    predictions = {}
    for stock in get_stocks():
        try:
            features = calculate_features_from_live_data(stock)
            if features is None:
                predictions[stock] = {"error": "Failed to calculate features"}
                continue
            
            # Normalize features
            features = normalize_features(features)
            
            features_array = np.array(features).reshape(1, -1)
            prediction = model.predict_proba(features_array)[0][1]
            
            predictions[stock] = {
                "prediction": float(prediction),
                "features": features.tolist()
            }
        except Exception as e:
            predictions[stock] = {"error": str(e)}
    return predictions

def main():
    predictions = predict_all()
    print(json.dumps(predictions))

if __name__ == "__main__":
    main() 


