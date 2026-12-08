import type { ReactNode } from "react";
import type { LucideIcon } from "lucide-react";

interface Props {
  icon: LucideIcon;
  children: ReactNode;
  id?: string;
  className?: string;
}

export default function PanelHeading({ icon: Icon, children, id, className }: Props) {
  return (
    <h2 id={id} className={`panel-heading${className ? ` ${className}` : ""}`}>
      <Icon className="panel-heading-icon" size={20} strokeWidth={1.8} aria-hidden="true" />
      {children}
    </h2>
  );
}
