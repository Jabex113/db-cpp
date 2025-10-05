#include "database.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <iostream>
#include <filesystem>

namespace databos {


void Row::setValue(const std::string& columnName, const ColumnValue& value) {
    data[columnName] = value;
}

ColumnValue Row::getValue(const std::string& columnName) const {
    auto it = data.find(columnName);
    if (it != data.end()) {
        return it->second;
    }
    return std::string("");
}

bool Row::hasColumn(const std::string& columnName) const {
    return data.find(columnName) != data.end();
}


Table::Table(const std::string& tableName) : name(tableName) {}

void Table::addColumn(const Column& column) {
    columns.push_back(column);
}

void Table::insertRow(const Row& row) {
    rows.push_back(row);
}

std::vector<Row> Table::selectAll() const {
    return rows;
}


bool compareValues(const ColumnValue& left, const std::string& op, const ColumnValue& right) {
    if (left.index() != right.index()) {
        return false;
    }
    
    if (std::holds_alternative<int>(left)) {
        int l = std::get<int>(left);
        int r = std::get<int>(right);
        if (op == "=") return l == r;
        if (op == "!=") return l != r;
        if (op == ">") return l > r;
        if (op == "<") return l < r;
        if (op == ">=") return l >= r;
        if (op == "<=") return l <= r;
    } else if (std::holds_alternative<double>(left)) {
        double l = std::get<double>(left);
        double r = std::get<double>(right);
        if (op == "=") return l == r;
        if (op == "!=") return l != r;
        if (op == ">") return l > r;
        if (op == "<") return l < r;
        if (op == ">=") return l >= r;
        if (op == "<=") return l <= r;
    } else if (std::holds_alternative<std::string>(left)) {
        std::string l = std::get<std::string>(left);
        std::string r = std::get<std::string>(right);
        if (op == "=") return l == r;
        if (op == "!=") return l != r;
        if (op == ">") return l > r;
        if (op == "<") return l < r;
        if (op == ">=") return l >= r;
        if (op == "<=") return l <= r;
    }
    
    return false;
}

std::vector<Row> Table::selectWhere(const std::string& columnName, 
                                     const std::string& op, 
                                     const ColumnValue& value) const {
    std::vector<Row> result;
    for (const auto& row : rows) {
        if (row.hasColumn(columnName)) {
            ColumnValue colValue = row.getValue(columnName);
            if (compareValues(colValue, op, value)) {
                result.push_back(row);
            }
        }
    }
    return result;
}

bool Table::updateRows(const std::string& columnName, 
                       const ColumnValue& newValue,
                       const std::string& whereColumn,
                       const std::string& op,
                       const ColumnValue& whereValue) {
    bool updated = false;
    for (auto& row : rows) {
        if (row.hasColumn(whereColumn)) {
            ColumnValue colValue = row.getValue(whereColumn);
            if (compareValues(colValue, op, whereValue)) {
                row.setValue(columnName, newValue);
                updated = true;
            }
        }
    }
    return updated;
}

bool Table::deleteRows(const std::string& columnName,
                       const std::string& op,
                       const ColumnValue& value) {
    size_t initialSize = rows.size();
    rows.erase(
        std::remove_if(rows.begin(), rows.end(),
            [&](const Row& row) {
                if (row.hasColumn(columnName)) {
                    ColumnValue colValue = row.getValue(columnName);
                    return compareValues(colValue, op, value);
                }
                return false;
            }),
        rows.end()
    );
    return rows.size() < initialSize;
}


std::string Table::serialize() const {
    std::stringstream ss;
    ss << "TABLE:" << name << "\n";
    ss << "COLUMNS:" << columns.size() << "\n";
    
    for (const auto& col : columns) {
        ss << col.name << "|" << static_cast<int>(col.type) << "|" << col.size << "\n";
    }
    
    ss << "ROWS:" << rows.size() << "\n";
    for (const auto& row : rows) {
        ss << "ROW\n";
        for (const auto& [colName, value] : row.data) {
            ss << colName << "|";
            if (std::holds_alternative<int>(value)) {
                ss << "INT|" << std::get<int>(value);
            } else if (std::holds_alternative<double>(value)) {
                ss << "FLOAT|" << std::get<double>(value);
            } else if (std::holds_alternative<std::string>(value)) {
                std::string str = std::get<std::string>(value);
                
                for (size_t i = 0; i < str.length(); i++) {
                    if (str[i] == '\n') str.replace(i, 1, "\\n");
                }
                ss << "VARCHAR|" << str;
            }
            ss << "\n";
        }
    }
    
    return ss.str();
}

std::shared_ptr<Table> Table::deserialize(const std::string& data) {
    std::istringstream iss(data);
    std::string line;
    
    
    std::getline(iss, line);
    if (line.substr(0, 6) != "TABLE:") return nullptr;
    std::string tableName = line.substr(6);
    
    auto table = std::make_shared<Table>(tableName);
    
    
    std::getline(iss, line);
    if (line.substr(0, 8) != "COLUMNS:") return nullptr;
    int numColumns = std::stoi(line.substr(8));
    
    for (int i = 0; i < numColumns; i++) {
        std::getline(iss, line);
        std::istringstream colStream(line);
        std::string name, typeStr, sizeStr;
        std::getline(colStream, name, '|');
        std::getline(colStream, typeStr, '|');
        std::getline(colStream, sizeStr, '|');
        
        DataType type = static_cast<DataType>(std::stoi(typeStr));
        int size = std::stoi(sizeStr);
        table->addColumn(Column(name, type, size));
    }
    
    
    std::getline(iss, line);
    if (line.substr(0, 5) != "ROWS:") return nullptr;
    int numRows = std::stoi(line.substr(5));
    
    for (int i = 0; i < numRows; i++) {
        std::getline(iss, line); 
        Row row;
        
        for (size_t j = 0; j < table->columns.size(); j++) {
            if (!std::getline(iss, line)) break;
            std::istringstream valueStream(line);
            std::string colName, typeStr, valueStr;
            std::getline(valueStream, colName, '|');
            std::getline(valueStream, typeStr, '|');
            std::getline(valueStream, valueStr);
            
            if (typeStr == "INT") {
                row.setValue(colName, std::stoi(valueStr));
            } else if (typeStr == "FLOAT") {
                row.setValue(colName, std::stod(valueStr));
            } else if (typeStr == "VARCHAR") {
                
                for (size_t k = 0; k < valueStr.length() - 1; k++) {
                    if (valueStr[k] == '\\' && valueStr[k+1] == 'n') {
                        valueStr.replace(k, 2, "\n");
                    }
                }
                row.setValue(colName, valueStr);
            }
        }
        
        table->insertRow(row);
    }
    
    return table;
}


Database::Database(const std::string& path) : dbPath(path) {
    loadFromFile();
}

bool Database::createTable(const std::string& tableName, const std::vector<Column>& columns) {
    if (tables.find(tableName) != tables.end()) {
        return false; 
    }
    
    auto table = std::make_shared<Table>(tableName);
    for (const auto& col : columns) {
        table->addColumn(col);
    }
    
    tables[tableName] = table;
    saveToFile();
    return true;
}

bool Database::dropTable(const std::string& tableName) {
    auto it = tables.find(tableName);
    if (it == tables.end()) {
        return false;
    }
    
    tables.erase(it);
    saveToFile();
    return true;
}

std::shared_ptr<Table> Database::getTable(const std::string& tableName) {
    auto it = tables.find(tableName);
    if (it != tables.end()) {
        return it->second;
    }
    return nullptr;
}

bool Database::saveToFile() {
    try {
        std::filesystem::create_directories(dbPath);
        
        for (const auto& [tableName, table] : tables) {
            std::string filename = dbPath + "/" + tableName + ".dbt";
            std::ofstream file(filename);
            if (file.is_open()) {
                file << table->serialize();
                file.close();
            }
        }
        return true;
    } catch (const std::exception& e) {
        std::cerr << "Error saving database: " << e.what() << std::endl;
        return false;
    }
}

bool Database::loadFromFile() {
    try {
        if (!std::filesystem::exists(dbPath)) {
            return true; 
        }
        
        for (const auto& entry : std::filesystem::directory_iterator(dbPath)) {
            if (entry.path().extension() == ".dbt") {
                std::ifstream file(entry.path());
                if (file.is_open()) {
                    std::stringstream buffer;
                    buffer << file.rdbuf();
                    file.close();
                    
                    auto table = Table::deserialize(buffer.str());
                    if (table) {
                        tables[table->getName()] = table;
                    }
                }
            }
        }
        return true;
    } catch (const std::exception& e) {
        std::cerr << "Error loading database: " << e.what() << std::endl;
        return false;
    }
}

std::vector<std::string> Database::getTableNames() const {
    std::vector<std::string> names;
    for (const auto& [name, _] : tables) {
        names.push_back(name);
    }
    return names;
}

} 
