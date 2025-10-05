#ifndef DATABASE_H
#define DATABASE_H

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <variant>

namespace databos {


enum class DataType {
    INT,
    FLOAT,
    VARCHAR
};


using ColumnValue = std::variant<int, double, std::string>;


struct Column {
    std::string name;
    DataType type;
    int size; 
    
    Column(const std::string& n, DataType t, int s = 0) 
        : name(n), type(t), size(s) {}
};


class Row {
public:
    std::map<std::string, ColumnValue> data;
    
    void setValue(const std::string& columnName, const ColumnValue& value);
    ColumnValue getValue(const std::string& columnName) const;
    bool hasColumn(const std::string& columnName) const;
};


class Table {
private:
    std::string name;
    std::vector<Column> columns;
    std::vector<Row> rows;
    
public:
    Table(const std::string& tableName);
    
    void addColumn(const Column& column);
    void insertRow(const Row& row);
    std::vector<Row> selectAll() const;
    std::vector<Row> selectWhere(const std::string& columnName, 
                                   const std::string& op, 
                                   const ColumnValue& value) const;
    bool updateRows(const std::string& columnName, 
                    const ColumnValue& newValue,
                    const std::string& whereColumn,
                    const std::string& op,
                    const ColumnValue& whereValue);
    bool deleteRows(const std::string& columnName,
                    const std::string& op,
                    const ColumnValue& value);
    
    const std::string& getName() const { return name; }
    const std::vector<Column>& getColumns() const { return columns; }
    const std::vector<Row>& getRows() const { return rows; }
    size_t getRowCount() const { return rows.size(); }
    
    
    std::string serialize() const;
    static std::shared_ptr<Table> deserialize(const std::string& data);
};


class Database {
private:
    std::map<std::string, std::shared_ptr<Table>> tables;
    std::string dbPath;
    
public:
    Database(const std::string& path = "./databos_storage");
    
    bool createTable(const std::string& tableName, const std::vector<Column>& columns);
    bool dropTable(const std::string& tableName);
    std::shared_ptr<Table> getTable(const std::string& tableName);
    
    bool saveToFile();
    bool loadFromFile();
    
    std::vector<std::string> getTableNames() const;
};

} 

#endif 
