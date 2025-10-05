#include "parser.h"
#include <sstream>
#include <algorithm>
#include <cctype>

namespace databos {

std::string Parser::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, last - first + 1);
}

std::string Parser::toUpper(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(), ::toupper);
    return result;
}

DataType Parser::stringToDataType(const std::string& typeStr) {
    std::string upper = toUpper(typeStr);
    if (upper.find("INT") != std::string::npos) return DataType::INT;
    if (upper.find("FLOAT") != std::string::npos || upper.find("DOUBLE") != std::string::npos) 
        return DataType::FLOAT;
    if (upper.find("VARCHAR") != std::string::npos || upper.find("TEXT") != std::string::npos || 
        upper.find("STRING") != std::string::npos) 
        return DataType::VARCHAR;
    return DataType::VARCHAR; 
}

ColumnValue Parser::parseValue(const std::string& value, DataType type) {
    std::string trimmed = trim(value);
    
    
    if ((trimmed.front() == '\'' && trimmed.back() == '\'') ||
        (trimmed.front() == '"' && trimmed.back() == '"')) {
        trimmed = trimmed.substr(1, trimmed.length() - 2);
    }
    
    switch (type) {
        case DataType::INT:
            return std::stoi(trimmed);
        case DataType::FLOAT:
            return std::stod(trimmed);
        case DataType::VARCHAR:
        default:
            return trimmed;
    }
}

std::vector<std::string> Parser::tokenize(const std::string& query) {
    std::vector<std::string> tokens;
    std::string current;
    bool inQuotes = false;
    char quoteChar = '\0';
    
    for (size_t i = 0; i < query.length(); i++) {
        char c = query[i];
        
        if ((c == '\'' || c == '"') && !inQuotes) {
            inQuotes = true;
            quoteChar = c;
            current += c;
        } else if (c == quoteChar && inQuotes) {
            inQuotes = false;
            current += c;
        } else if ((c == ' ' || c == ',' || c == '(' || c == ')' || c == ';') && !inQuotes) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            if (c == ',' || c == '(' || c == ')') {
                tokens.push_back(std::string(1, c));
            }
        } else {
            current += c;
        }
    }
    
    if (!current.empty()) {
        tokens.push_back(current);
    }
    
    return tokens;
}

ParsedCommand Parser::parse(const std::string& query) {
    ParsedCommand cmd;
    std::vector<std::string> tokens = tokenize(query);
    
    if (tokens.empty()) {
        cmd.errorMessage = "Empty query";
        return cmd;
    }
    
    std::string firstToken = toUpper(tokens[0]);
    
    
    if (firstToken == "EXIT" || firstToken == "QUIT") {
        cmd.type = CommandType::EXIT;
        return cmd;
    }
    
    
    if (firstToken == "HELP") {
        cmd.type = CommandType::HELP;
        return cmd;
    }
    
    
    if (firstToken == "SHOW" && tokens.size() > 1 && toUpper(tokens[1]) == "TABLES") {
        cmd.type = CommandType::SHOW_TABLES;
        return cmd;
    }
    
    
    if (firstToken == "DESCRIBE" || firstToken == "DESC") {
        if (tokens.size() < 2) {
            cmd.errorMessage = "DESCRIBE requires table name";
            return cmd;
        }
        cmd.type = CommandType::DESCRIBE;
        cmd.tableName = tokens[1];
        return cmd;
    }
    
    
    if (firstToken == "CREATE" && tokens.size() > 2 && toUpper(tokens[1]) == "TABLE") {
        cmd.type = CommandType::CREATE_TABLE;
        cmd.tableName = tokens[2];
        
        
        size_t parenStart = 3;
        while (parenStart < tokens.size() && tokens[parenStart] != "(") parenStart++;
        
        if (parenStart >= tokens.size()) {
            cmd.errorMessage = "Missing column definitions";
            return cmd;
        }
        
        parenStart++;
        for (size_t i = parenStart; i < tokens.size(); i++) {
            if (tokens[i] == ")") break;
            if (tokens[i] == ",") continue;
            
            if (i + 1 < tokens.size() && tokens[i+1] != "," && tokens[i+1] != ")") {
                std::string colName = tokens[i];
                std::string colType = tokens[i+1];
                DataType type = stringToDataType(colType);
                int size = 255; 
                
                
                if (colType.find('(') != std::string::npos) {
                    size_t start = colType.find('(');
                    size_t end = colType.find(')');
                    if (end != std::string::npos) {
                        std::string sizeStr = colType.substr(start + 1, end - start - 1);
                        size = std::stoi(sizeStr);
                        colType = colType.substr(0, start);
                        type = stringToDataType(colType);
                    }
                } else if (i + 2 < tokens.size() && tokens[i+2] == "(") {
                    
                    if (i + 4 < tokens.size() && tokens[i+4] == ")") {
                        size = std::stoi(tokens[i+3]);
                        i += 3; 
                    }
                }
                
                cmd.columns.push_back(Column(colName, type, size));
                i++; 
            }
        }
        
        return cmd;
    }
    
    
    if (firstToken == "DROP" && tokens.size() > 2 && toUpper(tokens[1]) == "TABLE") {
        cmd.type = CommandType::DROP_TABLE;
        cmd.tableName = tokens[2];
        return cmd;
    }
    
    
    if (firstToken == "INSERT" && tokens.size() > 2 && toUpper(tokens[1]) == "INTO") {
        cmd.type = CommandType::INSERT;
        cmd.tableName = tokens[2];
        
        
        size_t valuesIdx = 0;
        for (size_t i = 0; i < tokens.size(); i++) {
            if (toUpper(tokens[i]) == "VALUES") {
                valuesIdx = i;
                break;
            }
        }
        
        if (valuesIdx == 0) {
            cmd.errorMessage = "Missing VALUES clause";
            return cmd;
        }
        
        
        std::vector<std::string> columnNames;
        size_t colStart = 3;
        while (colStart < valuesIdx && tokens[colStart] != "(") colStart++;
        colStart++;
        
        for (size_t i = colStart; i < valuesIdx; i++) {
            if (tokens[i] == ")" || tokens[i] == ",") continue;
            columnNames.push_back(tokens[i]);
        }
        
        
        std::vector<std::string> values;
        size_t valStart = valuesIdx + 1;
        while (valStart < tokens.size() && tokens[valStart] != "(") valStart++;
        valStart++;
        
        for (size_t i = valStart; i < tokens.size(); i++) {
            if (tokens[i] == ")" || tokens[i] == ",") continue;
            values.push_back(tokens[i]);
        }
        
        
        for (size_t i = 0; i < columnNames.size() && i < values.size(); i++) {
            cmd.values[columnNames[i]] = values[i]; 
        }
        
        return cmd;
    }
    
    
    if (firstToken == "SELECT") {
        cmd.type = CommandType::SELECT;
        
        
        size_t fromIdx = 0;
        for (size_t i = 1; i < tokens.size(); i++) {
            if (toUpper(tokens[i]) == "FROM") {
                fromIdx = i;
                break;
            }
            if (tokens[i] != ",") {
                cmd.selectColumns.push_back(tokens[i]);
            }
        }
        
        if (fromIdx == 0 || fromIdx + 1 >= tokens.size()) {
            cmd.errorMessage = "Missing FROM clause";
            return cmd;
        }
        
        cmd.tableName = tokens[fromIdx + 1];
        
        
        size_t whereIdx = 0;
        for (size_t i = fromIdx; i < tokens.size(); i++) {
            if (toUpper(tokens[i]) == "WHERE") {
                whereIdx = i;
                break;
            }
        }
        
        if (whereIdx > 0 && whereIdx + 3 <= tokens.size()) {
            cmd.hasWhere = true;
            cmd.whereColumn = tokens[whereIdx + 1];
            cmd.whereOp = tokens[whereIdx + 2];
            cmd.whereValue = tokens[whereIdx + 3]; 
        }
        
        return cmd;
    }
    
    
    if (firstToken == "UPDATE") {
        cmd.type = CommandType::UPDATE;
        if (tokens.size() < 2) {
            cmd.errorMessage = "Missing table name";
            return cmd;
        }
        cmd.tableName = tokens[1];
        
        
        size_t setIdx = 0;
        for (size_t i = 0; i < tokens.size(); i++) {
            if (toUpper(tokens[i]) == "SET") {
                setIdx = i;
                break;
            }
        }
        
        if (setIdx == 0 || setIdx + 3 > tokens.size()) {
            cmd.errorMessage = "Missing or invalid SET clause";
            return cmd;
        }
        
        cmd.updateColumn = tokens[setIdx + 1];
        
        size_t valueIdx = setIdx + 2;
        if (tokens[valueIdx] == "=") valueIdx++;
        cmd.updateValue = tokens[valueIdx]; 
        
        
        size_t whereIdx = 0;
        for (size_t i = setIdx; i < tokens.size(); i++) {
            if (toUpper(tokens[i]) == "WHERE") {
                whereIdx = i;
                break;
            }
        }
        
        if (whereIdx > 0 && whereIdx + 3 <= tokens.size()) {
            cmd.hasWhere = true;
            cmd.whereColumn = tokens[whereIdx + 1];
            cmd.whereOp = tokens[whereIdx + 2];
            cmd.whereValue = tokens[whereIdx + 3]; 
        }
        
        return cmd;
    }
    
    
    if (firstToken == "DELETE") {
        cmd.type = CommandType::DELETE;
        
        
        size_t fromIdx = 0;
        for (size_t i = 0; i < tokens.size(); i++) {
            if (toUpper(tokens[i]) == "FROM") {
                fromIdx = i;
                break;
            }
        }
        
        if (fromIdx == 0 || fromIdx + 1 >= tokens.size()) {
            cmd.errorMessage = "Missing FROM clause";
            return cmd;
        }
        
        cmd.tableName = tokens[fromIdx + 1];
        
        
        size_t whereIdx = 0;
        for (size_t i = fromIdx; i < tokens.size(); i++) {
            if (toUpper(tokens[i]) == "WHERE") {
                whereIdx = i;
                break;
            }
        }
        
        if (whereIdx > 0 && whereIdx + 3 <= tokens.size()) {
            cmd.hasWhere = true;
            cmd.whereColumn = tokens[whereIdx + 1];
            cmd.whereOp = tokens[whereIdx + 2];
            cmd.whereValue = tokens[whereIdx + 3]; 
        }
        
        return cmd;
    }
    
    cmd.errorMessage = "Unknown command: " + firstToken;
    return cmd;
}

} 
