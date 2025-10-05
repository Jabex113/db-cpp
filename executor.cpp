#include "executor.h"
#include <iostream>
#include <iomanip>
#include <sstream>

namespace databos {

Executor::Executor(Database& database) : db(database) {}

std::string Executor::dataTypeToString(DataType type) {
    switch (type) {
        case DataType::INT: return "INT";
        case DataType::FLOAT: return "FLOAT";
        case DataType::VARCHAR: return "VARCHAR";
        default: return "UNKNOWN";
    }
}

void Executor::printRow(const Row& row, const std::vector<Column>& columns, 
                       const std::vector<std::string>& selectCols) {
    bool selectAll = selectCols.empty() || 
                     (selectCols.size() == 1 && selectCols[0] == "*");
    
    for (const auto& col : columns) {
        if (!selectAll) {
            bool found = false;
            for (const auto& selCol : selectCols) {
                if (selCol == col.name) {
                    found = true;
                    break;
                }
            }
            if (!found) continue;
        }
        
        if (row.hasColumn(col.name)) {
            ColumnValue value = row.getValue(col.name);
            std::cout << "| ";
            
            if (std::holds_alternative<int>(value)) {
                std::cout << std::setw(15) << std::get<int>(value);
            } else if (std::holds_alternative<double>(value)) {
                std::cout << std::setw(15) << std::fixed << std::setprecision(2) 
                         << std::get<double>(value);
            } else if (std::holds_alternative<std::string>(value)) {
                std::string str = std::get<std::string>(value);
                if (str.length() > 15) str = str.substr(0, 12) + "...";
                std::cout << std::setw(15) << str;
            }
            std::cout << " ";
        } else {
            std::cout << "| " << std::setw(15) << "NULL" << " ";
        }
    }
    std::cout << "|" << std::endl;
}

void Executor::printTable(const std::vector<Row>& rows, const std::vector<Column>& columns,
                         const std::vector<std::string>& selectCols) {
    if (rows.empty()) {
        std::cout << "Empty set (0 rows)" << std::endl;
        return;
    }
    
    bool selectAll = selectCols.empty() || 
                     (selectCols.size() == 1 && selectCols[0] == "*");
    
    
    std::cout << std::string(columns.size() * 19, '-') << std::endl;
    for (const auto& col : columns) {
        if (!selectAll) {
            bool found = false;
            for (const auto& selCol : selectCols) {
                if (selCol == col.name) {
                    found = true;
                    break;
                }
            }
            if (!found) continue;
        }
        std::cout << "| " << std::setw(15) << col.name << " ";
    }
    std::cout << "|" << std::endl;
    std::cout << std::string(columns.size() * 19, '-') << std::endl;
    
    
    for (const auto& row : rows) {
        printRow(row, columns, selectCols);
    }
    
    std::cout << std::string(columns.size() * 19, '-') << std::endl;
    std::cout << rows.size() << " row(s) returned" << std::endl;
}

std::string Executor::execute(const ParsedCommand& cmd) {
    std::stringstream result;
    
    switch (cmd.type) {
        case CommandType::CREATE_TABLE: {
            if (db.createTable(cmd.tableName, cmd.columns)) {
                result << "\033[32m✓\033[0m Table '\033[36m" << cmd.tableName << "\033[0m' created successfully";
            } else {
                result << "\033[31m✗\033[0m Error: Table '\033[36m" << cmd.tableName << "\033[0m' already exists";
            }
            break;
        }
        
        case CommandType::DROP_TABLE: {
            if (db.dropTable(cmd.tableName)) {
                result << "\033[32m✓\033[0m Table '\033[36m" << cmd.tableName << "\033[0m' dropped successfully";
            } else {
                result << "\033[31m✗\033[0m Error: Table '\033[36m" << cmd.tableName << "\033[0m' does not exist";
            }
            break;
        }
        
        case CommandType::INSERT: {
            auto table = db.getTable(cmd.tableName);
            if (!table) {
                result << "\033[31m✗\033[0m Error: Table '\033[36m" << cmd.tableName << "\033[0m' does not exist";
                break;
            }
            
            Row row;
            const auto& columns = table->getColumns();
            
            for (const auto& [colName, valueStr] : cmd.values) {
                
                DataType colType = DataType::VARCHAR;
                for (const auto& col : columns) {
                    if (col.name == colName) {
                        colType = col.type;
                        break;
                    }
                }
                
                
                std::string strValue = std::get<std::string>(valueStr);
                ColumnValue actualValue;
                
                if (colType == DataType::INT) {
                    
                    if ((strValue.front() == '\'' && strValue.back() == '\'') ||
                        (strValue.front() == '"' && strValue.back() == '"')) {
                        strValue = strValue.substr(1, strValue.length() - 2);
                    }
                    actualValue = std::stoi(strValue);
                } else if (colType == DataType::FLOAT) {
                    if ((strValue.front() == '\'' && strValue.back() == '\'') ||
                        (strValue.front() == '"' && strValue.back() == '"')) {
                        strValue = strValue.substr(1, strValue.length() - 2);
                    }
                    actualValue = std::stod(strValue);
                } else {
                    
                    if ((strValue.front() == '\'' && strValue.back() == '\'') ||
                        (strValue.front() == '"' && strValue.back() == '"')) {
                        strValue = strValue.substr(1, strValue.length() - 2);
                    }
                    actualValue = strValue;
                }
                
                row.setValue(colName, actualValue);
            }
            
            table->insertRow(row);
            db.saveToFile();
            result << "\033[32m✓\033[0m 1 row inserted into '\033[36m" << cmd.tableName << "\033[0m'";
            break;
        }
        
        case CommandType::SELECT: {
            auto table = db.getTable(cmd.tableName);
            if (!table) {
                result << "\033[31m✗\033[0m Error: Table '\033[36m" << cmd.tableName << "\033[0m' does not exist";
                break;
            }
            
            std::vector<Row> rows;
            
            if (cmd.hasWhere) {
                
                const auto& columns = table->getColumns();
                DataType colType = DataType::VARCHAR;
                for (const auto& col : columns) {
                    if (col.name == cmd.whereColumn) {
                        colType = col.type;
                        break;
                    }
                }
                
                
                std::string strValue = std::get<std::string>(cmd.whereValue);
                ColumnValue actualValue;
                
                if (colType == DataType::INT) {
                    if ((strValue.front() == '\'' && strValue.back() == '\'') ||
                        (strValue.front() == '"' && strValue.back() == '"')) {
                        strValue = strValue.substr(1, strValue.length() - 2);
                    }
                    actualValue = std::stoi(strValue);
                } else if (colType == DataType::FLOAT) {
                    if ((strValue.front() == '\'' && strValue.back() == '\'') ||
                        (strValue.front() == '"' && strValue.back() == '"')) {
                        strValue = strValue.substr(1, strValue.length() - 2);
                    }
                    actualValue = std::stod(strValue);
                } else {
                    if ((strValue.front() == '\'' && strValue.back() == '\'') ||
                        (strValue.front() == '"' && strValue.back() == '"')) {
                        strValue = strValue.substr(1, strValue.length() - 2);
                    }
                    actualValue = strValue;
                }
                
                rows = table->selectWhere(cmd.whereColumn, cmd.whereOp, actualValue);
            } else {
                rows = table->selectAll();
            }
            
            printTable(rows, table->getColumns(), cmd.selectColumns);
            return ""; 
        }
        
        case CommandType::UPDATE: {
            auto table = db.getTable(cmd.tableName);
            if (!table) {
                result << "\033[31m✗\033[0m Error: Table '\033[36m" << cmd.tableName << "\033[0m' does not exist";
                break;
            }
            
            if (!cmd.hasWhere) {
                result << "\033[33m⚠\033[0m  Error: UPDATE requires WHERE clause for safety";
                break;
            }
            
            const auto& columns = table->getColumns();
            
            
            DataType updateColType = DataType::VARCHAR;
            for (const auto& col : columns) {
                if (col.name == cmd.updateColumn) {
                    updateColType = col.type;
                    break;
                }
            }
            
            std::string updateStrValue = std::get<std::string>(cmd.updateValue);
            ColumnValue actualUpdateValue;
            
            if (updateColType == DataType::INT) {
                if ((updateStrValue.front() == '\'' && updateStrValue.back() == '\'') ||
                    (updateStrValue.front() == '"' && updateStrValue.back() == '"')) {
                    updateStrValue = updateStrValue.substr(1, updateStrValue.length() - 2);
                }
                actualUpdateValue = std::stoi(updateStrValue);
            } else if (updateColType == DataType::FLOAT) {
                if ((updateStrValue.front() == '\'' && updateStrValue.back() == '\'') ||
                    (updateStrValue.front() == '"' && updateStrValue.back() == '"')) {
                    updateStrValue = updateStrValue.substr(1, updateStrValue.length() - 2);
                }
                actualUpdateValue = std::stod(updateStrValue);
            } else {
                if ((updateStrValue.front() == '\'' && updateStrValue.back() == '\'') ||
                    (updateStrValue.front() == '"' && updateStrValue.back() == '"')) {
                    updateStrValue = updateStrValue.substr(1, updateStrValue.length() - 2);
                }
                actualUpdateValue = updateStrValue;
            }
            
            
            DataType whereColType = DataType::VARCHAR;
            for (const auto& col : columns) {
                if (col.name == cmd.whereColumn) {
                    whereColType = col.type;
                    break;
                }
            }
            
            std::string whereStrValue = std::get<std::string>(cmd.whereValue);
            ColumnValue actualWhereValue;
            
            if (whereColType == DataType::INT) {
                if ((whereStrValue.front() == '\'' && whereStrValue.back() == '\'') ||
                    (whereStrValue.front() == '"' && whereStrValue.back() == '"')) {
                    whereStrValue = whereStrValue.substr(1, whereStrValue.length() - 2);
                }
                actualWhereValue = std::stoi(whereStrValue);
            } else if (whereColType == DataType::FLOAT) {
                if ((whereStrValue.front() == '\'' && whereStrValue.back() == '\'') ||
                    (whereStrValue.front() == '"' && whereStrValue.back() == '"')) {
                    whereStrValue = whereStrValue.substr(1, whereStrValue.length() - 2);
                }
                actualWhereValue = std::stod(whereStrValue);
            } else {
                if ((whereStrValue.front() == '\'' && whereStrValue.back() == '\'') ||
                    (whereStrValue.front() == '"' && whereStrValue.back() == '"')) {
                    whereStrValue = whereStrValue.substr(1, whereStrValue.length() - 2);
                }
                actualWhereValue = whereStrValue;
            }
            
            if (table->updateRows(cmd.updateColumn, actualUpdateValue, 
                                 cmd.whereColumn, cmd.whereOp, actualWhereValue)) {
                db.saveToFile();
                result << "\033[32m✓\033[0m Row(s) updated in '\033[36m" << cmd.tableName << "\033[0m'";
            } else {
                result << "\033[33m⚠\033[0m  No rows matched the WHERE condition";
            }
            break;
        }
        
        case CommandType::DELETE: {
            auto table = db.getTable(cmd.tableName);
            if (!table) {
                result << "\033[31m✗\033[0m Error: Table '\033[36m" << cmd.tableName << "\033[0m' does not exist";
                break;
            }
            
            if (!cmd.hasWhere) {
                result << "\033[33m⚠\033[0m  Error: DELETE requires WHERE clause for safety";
                break;
            }
            
            
            const auto& columns = table->getColumns();
            DataType whereColType = DataType::VARCHAR;
            for (const auto& col : columns) {
                if (col.name == cmd.whereColumn) {
                    whereColType = col.type;
                    break;
                }
            }
            
            std::string whereStrValue = std::get<std::string>(cmd.whereValue);
            ColumnValue actualWhereValue;
            
            if (whereColType == DataType::INT) {
                if ((whereStrValue.front() == '\'' && whereStrValue.back() == '\'') ||
                    (whereStrValue.front() == '"' && whereStrValue.back() == '"')) {
                    whereStrValue = whereStrValue.substr(1, whereStrValue.length() - 2);
                }
                actualWhereValue = std::stoi(whereStrValue);
            } else if (whereColType == DataType::FLOAT) {
                if ((whereStrValue.front() == '\'' && whereStrValue.back() == '\'') ||
                    (whereStrValue.front() == '"' && whereStrValue.back() == '"')) {
                    whereStrValue = whereStrValue.substr(1, whereStrValue.length() - 2);
                }
                actualWhereValue = std::stod(whereStrValue);
            } else {
                if ((whereStrValue.front() == '\'' && whereStrValue.back() == '\'') ||
                    (whereStrValue.front() == '"' && whereStrValue.back() == '"')) {
                    whereStrValue = whereStrValue.substr(1, whereStrValue.length() - 2);
                }
                actualWhereValue = whereStrValue;
            }
            
            if (table->deleteRows(cmd.whereColumn, cmd.whereOp, actualWhereValue)) {
                db.saveToFile();
                result << "\033[32m✓\033[0m Row(s) deleted from '\033[36m" << cmd.tableName << "\033[0m'";
            } else {
                result << "\033[33m⚠\033[0m  No rows matched the WHERE condition";
            }
            break;
        }
        
        case CommandType::SHOW_TABLES: {
            auto tableNames = db.getTableNames();
            if (tableNames.empty()) {
                result << "\033[90mNo tables in database\033[0m";
            } else {
                result << "\033[1mTables in DATA-BOS:\033[0m\n";
                for (const auto& name : tableNames) {
                    result << "  \033[36m•\033[0m " << name << "\n";
                }
            }
            break;
        }
        
        case CommandType::DESCRIBE: {
            auto table = db.getTable(cmd.tableName);
            if (!table) {
                result << "\033[31m✗\033[0m Error: Table '\033[36m" << cmd.tableName << "\033[0m' does not exist";
                break;
            }
            
            result << "\033[1mTable:\033[0m \033[36m" << cmd.tableName << "\033[0m\n";
            result << "\033[1mColumns:\033[0m\n";
            for (const auto& col : table->getColumns()) {
                result << "  \033[36m•\033[0m " << col.name << " \033[90m(" << dataTypeToString(col.type);
                if (col.type == DataType::VARCHAR) {
                    result << "(" << col.size << ")";
                }
                result << ")\033[0m\n";
            }
            result << "\033[1mTotal rows:\033[0m " << table->getRowCount();
            break;
        }
        
        case CommandType::HELP: {
            result << "\n\033[1m=== DATA-BOS Database Commands ===\033[0m\n\n";
            result << "\033[36mCREATE TABLE\033[0m table_name (col1 type1, col2 type2, ...);\n";
            result << "  \033[90mTypes: INT, FLOAT, VARCHAR(size)\033[0m\n\n";
            result << "\033[36mDROP TABLE\033[0m table_name;\n\n";
            result << "\033[36mINSERT INTO\033[0m table_name (col1, col2) VALUES (val1, val2);\n\n";
            result << "\033[36mSELECT\033[0m * FROM table_name [WHERE column = value];\n";
            result << "  \033[90mOperators: =, !=, <, >, <=, >=\033[0m\n\n";
            result << "\033[36mUPDATE\033[0m table_name SET column = value WHERE condition;\n\n";
            result << "\033[36mDELETE FROM\033[0m table_name WHERE condition;\n\n";
            result << "\033[36mSHOW TABLES\033[0m;\n\n";
            result << "\033[36mDESCRIBE\033[0m table_name;\n\n";
            result << "\033[36mEXIT\033[0m or \033[36mQUIT\033[0m;\n";
            break;
        }
        
        default:
            result << "\033[31m✗\033[0m Error: " << cmd.errorMessage;
            break;
    }
    
    return result.str();
}

} 
