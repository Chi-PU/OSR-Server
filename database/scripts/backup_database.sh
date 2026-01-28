#!/bin/bash

# OSR Database Backup Script
# Run this daily via cron for automated backups

set -e

# Configuration
BACKUP_DIR="./backups"
DB_NAME="osr_game"
RETENTION_DAYS=30
TIMESTAMP=$(date +%Y%m%d_%H%M%S)
BACKUP_FILE="$BACKUP_DIR/osr_backup_$TIMESTAMP.sql.gz"

# Create backup directory if it doesn't exist
mkdir -p "$BACKUP_DIR"

echo "Starting backup at $(date)"

# Perform backup with compression
sudo -u postgres pg_dump $DB_NAME | gzip > "$BACKUP_FILE"

# Verify backup was created
if [ -f "$BACKUP_FILE" ]; then
    SIZE=$(du -h "$BACKUP_FILE" | cut -f1)
    echo "✓ Backup created: $BACKUP_FILE (Size: $SIZE)"
else
    echo "✗ Backup failed!"
    exit 1
fi

# Remove old backups
echo "Cleaning up old backups (keeping last $RETENTION_DAYS days)..."
find "$BACKUP_DIR" -name "osr_backup_*.sql.gz" -type f -mtime +$RETENTION_DAYS -delete

# Count remaining backups
BACKUP_COUNT=$(find "$BACKUP_DIR" -name "osr_backup_*.sql.gz" -type f | wc -l)
echo "Total backups: $BACKUP_COUNT"

echo "Backup completed at $(date)"

# Optional: Upload to cloud storage (uncomment and configure)
# aws s3 cp "$BACKUP_FILE" s3://your-bucket/backups/
# rclone copy "$BACKUP_FILE" remote:backups/

exit 0
